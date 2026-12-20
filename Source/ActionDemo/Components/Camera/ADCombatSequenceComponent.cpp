#include "Components/Camera/ADCombatSequenceComponent.h"
#include "Components/Combat/ADCombatTimeComponent.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "CineCameraActor.h"
#include "Character/Player/ADPlayerCharacter.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Components/SceneComponent.h"
#include "Core/ADLog.h"
#include "Engine/World.h"
#include "Game/ADPlayerController.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "LevelSequence.h"
#include "LevelSequenceActor.h"
#include "LevelSequencePlayer.h"
#include "MovieScene.h"
#include "MovieSceneSequencePlaybackSettings.h"
#include "Sections/MovieSceneCameraCutSection.h"
#include "Tracks/MovieSceneCameraCutTrack.h"

namespace
{
constexpr float MinimumSafeTimeDilation = 0.01f;
const FName HeroBindingTag(TEXT("Hero"));
const FName TargetBindingTag(TEXT("Target"));
}

UADCombatSequenceComponent::UADCombatSequenceComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UADCombatSequenceComponent::BeginCombatSequence(
	int32 NotifyInstanceID,
	UAnimSequenceBase* SourceAnimation,
	ULevelSequence* Sequence,
	float NotifyTriggerTime,
	float TotalDuration,
	EADCombatSequenceOriginPolicy OriginPolicy,
	bool bHideCombatHUD,
	bool bFreezeLookInput,
	bool bIgnoreMovementInput,
	bool bCompensateOwnerTimeDilation)
{
	AADPlayerCharacter* PlayerCharacter = GetPlayerCharacter();
	if (PlayerCharacter == nullptr || !PlayerCharacter->IsLocallyControlled()
		|| NotifyInstanceID == INDEX_NONE || SourceAnimation == nullptr || Sequence == nullptr)
	{
		return;
	}

	UADCombatComponent* CombatComponent = PlayerCharacter->GetCombatComponent();
	const FADCombatSnapshot Snapshot = CombatComponent != nullptr
		? CombatComponent->GetCombatSnapshot()
		: FADCombatSnapshot();
	if (!CombatComponent || !CombatComponent->IsCurrentActionAnimation(SourceAnimation)
		|| !Snapshot.bHasActiveAction || !Snapshot.CurrentActionTag.IsValid()
		|| Snapshot.CurrentActionSerial == INDEX_NONE)
	{
		UE_LOG(LogActionDemo, Warning,
			TEXT("无法启动战斗 Sequence：当前没有有效动作上下文。Character=%s Sequence=%s"),
			*GetNameSafe(PlayerCharacter), *GetNameSafe(Sequence));
		return;
	}

	ResetCombatSequence(true);

	ActiveNotifyInstanceID = NotifyInstanceID;
	ActiveSourceAnimation = SourceAnimation;
	ActiveSequence = Sequence;
	ActiveActionTag = Snapshot.CurrentActionTag;
	ActiveActionSerial = Snapshot.CurrentActionSerial;
	NotifyStartMontageTime = FMath::Max(0.0f, NotifyTriggerTime);
	NotifyDuration = FMath::Max(0.0f, TotalDuration);
	ActiveOriginPolicy = OriginPolicy;
	bActiveHideCombatHUD = bHideCombatHUD;
	bActiveFreezeLookInput = bFreezeLookInput;
	bActiveIgnoreMovementInput = bIgnoreMovementInput;
	bActiveCompensateOwnerTimeDilation = bCompensateOwnerTimeDilation;

	// 录制坐标契约：世界零点对应 Character Actor Root，+X 对应 Actor Forward。
	// 朝向只冻结启动瞬间的 Actor Yaw；目标朝向必须在通知开始前由动作系统完成。
	InitialOriginTransform = ResolveCurrentCharacterOriginTransform();
	OriginAnchor = NewObject<USceneComponent>(
		PlayerCharacter,
		MakeUniqueObjectName(PlayerCharacter, USceneComponent::StaticClass(), TEXT("CombatSequenceOrigin")),
		RF_Transient);
	if (OriginAnchor == nullptr)
	{
		UE_LOG(LogActionDemo, Error,
			TEXT("创建战斗 Sequence 原点失败。Character=%s Sequence=%s Action=%s Serial=%d"),
			*GetNameSafe(PlayerCharacter), *GetNameSafe(Sequence), *ActiveActionTag.ToString(), ActiveActionSerial);
		ResetCombatSequence(true);
		return;
	}
	PlayerCharacter->AddInstanceComponent(OriginAnchor);
	OriginAnchor->SetMobility(EComponentMobility::Movable);
	OriginAnchor->RegisterComponent();
	OriginAnchor->SetWorldTransform(InitialOriginTransform);

	FMovieSceneSequencePlaybackSettings PlaybackSettings;
	PlaybackSettings.bAutoPlay = false;
	PlaybackSettings.bDisableCameraCuts = false;
	PlaybackSettings.bHideHud = false;
	PlaybackSettings.bDisableLookAtInput = false;
	PlaybackSettings.bDisableMovementInput = false;
	PlaybackSettings.FinishCompletionStateOverride = EMovieSceneCompletionModeOverride::ForceRestoreState;
	ALevelSequenceActor* CreatedSequenceActor = nullptr;
	ActiveSequencePlayer = ULevelSequencePlayer::CreateLevelSequencePlayer(
		PlayerCharacter, Sequence, PlaybackSettings, CreatedSequenceActor);
	ActiveSequenceActor = CreatedSequenceActor;
	if (ActiveSequencePlayer == nullptr || ActiveSequenceActor == nullptr)
	{
		UE_LOG(LogActionDemo, Error,
			TEXT("创建 LevelSequencePlayer 失败。Character=%s Sequence=%s Action=%s Serial=%d"),
			*GetNameSafe(PlayerCharacter), *GetNameSafe(Sequence), *ActiveActionTag.ToString(), ActiveActionSerial);
		ResetCombatSequence(true);
		return;
	}

	BindOptionalActors();

	ApplyPresentationState();
	ActiveSequencePlayer->Play();
	ActiveSequencePlayer->Pause();
	EvaluateSequenceAtLocalTime(0.0f);
}

void UADCombatSequenceComponent::UpdateCombatSequence(
	int32 NotifyInstanceID,
	UAnimSequenceBase* SourceAnimation,
	FGameplayTag ActionTag,
	int32 ActionSerial)
{
	if (!IsActiveInstance(NotifyInstanceID, SourceAnimation, ActionTag, ActionSerial))
	{
		// 同一通知实例但动作上下文已失效，属于当前特写被取消；不同实例则是迟到回调。
		if (ActiveSequencePlayer != nullptr
			&& ActiveNotifyInstanceID == NotifyInstanceID
			&& ActiveSourceAnimation == SourceAnimation)
		{
			ResetCombatSequence(true);
		}
		return;
	}
	if (!IsActionContextCurrent())
	{
		ResetCombatSequence(true);
		return;
	}

	const float LocalTime = ResolveCurrentMontageLocalTime();
	if (LocalTime < -ResolveSequenceDisplayFrameSeconds())
	{
		ResetCombatSequence(true);
		return;
	}

	LastLocalTime = FMath::Clamp(LocalTime, 0.0f, NotifyDuration);
	UpdateOriginAnchor();
	EvaluateSequenceAtLocalTime(LastLocalTime);
}

void UADCombatSequenceComponent::EndCombatSequence(
	int32 NotifyInstanceID,
	UAnimSequenceBase* SourceAnimation,
	FGameplayTag ActionTag,
	int32 ActionSerial)
{
	if (!IsActiveInstance(NotifyInstanceID, SourceAnimation, ActionTag, ActionSerial))
	{
		if (ActiveSequencePlayer != nullptr
			&& ActiveNotifyInstanceID == NotifyInstanceID
			&& ActiveSourceAnimation == SourceAnimation)
		{
			ResetCombatSequence(true);
		}
		return;
	}

	const float EndTolerance = FMath::Max(ResolveSequenceDisplayFrameSeconds(), KINDA_SMALL_NUMBER);
	const bool bInterrupted = !IsActionContextCurrent()
		|| LastLocalTime + EndTolerance < NotifyDuration;
	if (!bInterrupted)
	{
		EvaluateSequenceAtLocalTime(NotifyDuration);
	}
	ResetCombatSequence(bInterrupted);
}

void UADCombatSequenceComponent::ResetCombatSequence(bool bRestoreGameplayView)
{
	AADPlayerCharacter* PlayerCharacter = GetPlayerCharacter();
	APlayerController* PlayerController = PresentationPlayerController;

	if (ActiveSequencePlayer != nullptr)
	{
		ActiveSequencePlayer->Stop();
	}

	RestorePresentationState();

	if (bRestoreGameplayView && PlayerController && PlayerCharacter && PlayerController->GetPawn() == PlayerCharacter)
	{
		PlayerController->SetViewTarget(PlayerCharacter);
	}

	if (ActiveSequenceActor != nullptr)
	{
		ActiveSequenceActor->Destroy();
	}
	if (OriginAnchor != nullptr)
	{
		OriginAnchor->DestroyComponent();
	}

	ActiveSequencePlayer = nullptr;
	ActiveSequenceActor = nullptr;
	OriginAnchor = nullptr;
	PresentationPlayerController = nullptr;
	ActiveSourceAnimation = nullptr;
	ActiveSequence = nullptr;
	ActiveNotifyInstanceID = INDEX_NONE;
	ActiveActionTag = FGameplayTag();
	ActiveActionSerial = INDEX_NONE;
	NotifyStartMontageTime = 0.0f;
	NotifyDuration = 0.0f;
	LastLocalTime = 0.0f;
	InitialOriginTransform = FTransform::Identity;
}

FTransform UADCombatSequenceComponent::ResolveOriginTransform(
	EADCombatSequenceOriginPolicy OriginPolicy,
	const FTransform& InitialTransform,
	const FTransform& CurrentOwnerTransform)
{
	switch (OriginPolicy)
	{
	case EADCombatSequenceOriginPolicy::FollowTransform:
		return CurrentOwnerTransform;
	case EADCombatSequenceOriginPolicy::FollowLocation:
	{
		FTransform Result = InitialTransform;
		Result.SetLocation(CurrentOwnerTransform.GetLocation());
		return Result;
	}
	case EADCombatSequenceOriginPolicy::SnapshotTransform:
	default:
		return InitialTransform;
	}
}

float UADCombatSequenceComponent::ResolveCompensatedCustomTimeDilation(
	float InitialCustomTimeDilation,
	float InitialEffectiveTimeDilation,
	float CurrentEffectiveTimeDilation)
{
	if (CurrentEffectiveTimeDilation <= MinimumSafeTimeDilation)
	{
		return InitialCustomTimeDilation;
	}
	return FMath::Clamp(
		InitialCustomTimeDilation * InitialEffectiveTimeDilation / CurrentEffectiveTimeDilation,
		MinimumSafeTimeDilation,
		100.0f);
}

bool UADCombatSequenceComponent::MatchesInstanceContext(
	int32 StoredNotifyInstanceID,
	const UAnimSequenceBase* StoredSourceAnimation,
	FGameplayTag StoredActionTag,
	int32 StoredActionSerial,
	int32 CallbackNotifyInstanceID,
	const UAnimSequenceBase* CallbackSourceAnimation,
	FGameplayTag CallbackActionTag,
	int32 CallbackActionSerial)
{
	return StoredNotifyInstanceID == CallbackNotifyInstanceID
		&& StoredSourceAnimation == CallbackSourceAnimation
		&& StoredActionTag == CallbackActionTag
		&& StoredActionSerial == CallbackActionSerial;
}

void UADCombatSequenceComponent::BeginPlay()
{
	Super::BeginPlay();
	if (auto* Character = GetPlayerCharacter(); Character && Character->GetCombatComponent())
	{
		Character->GetCombatComponent()->OnCombatActionEnded.AddUObject(this, &ThisClass::HandleActionEnded);
	}
}

void UADCombatSequenceComponent::HandleActionEnded(FGameplayTag ActionTag, int32 ActionSerial)
{
	// 取消后动画可能已经停更，不依赖下一次 NotifyTick/End 释放控制权。
	if (ActiveSequencePlayer && ActionSerial == ActiveActionSerial && ActionTag == ActiveActionTag)
	{
		ResetCombatSequence(true);
	}
}

void UADCombatSequenceComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (auto* Character = GetPlayerCharacter(); Character && Character->GetCombatComponent())
	{
		Character->GetCombatComponent()->OnCombatActionEnded.RemoveAll(this);
	}
	ResetCombatSequence(false);
	Super::EndPlay(EndPlayReason);
}

AADPlayerCharacter* UADCombatSequenceComponent::GetPlayerCharacter() const
{
	return Cast<AADPlayerCharacter>(GetOwner());
}

bool UADCombatSequenceComponent::IsActiveInstance(
	int32 NotifyInstanceID,
	UAnimSequenceBase* SourceAnimation,
	FGameplayTag ActionTag,
	int32 ActionSerial) const
{
	return ActiveSequencePlayer != nullptr
		&& MatchesInstanceContext(
			ActiveNotifyInstanceID,
			ActiveSourceAnimation,
			ActiveActionTag,
			ActiveActionSerial,
			NotifyInstanceID,
			SourceAnimation,
			ActionTag,
			ActionSerial);
}

bool UADCombatSequenceComponent::IsActionContextCurrent() const
{
	const AADPlayerCharacter* PlayerCharacter = GetPlayerCharacter();
	return PlayerCharacter != nullptr && !PlayerCharacter->IsDead()
		&& PlayerCharacter->GetCombatComponent() != nullptr
		&& PlayerCharacter->GetCombatComponent()->IsCurrentActionContext(ActiveActionTag, ActiveActionSerial);
}

float UADCombatSequenceComponent::ResolveCurrentMontageLocalTime() const
{
	const AADPlayerCharacter* PlayerCharacter = GetPlayerCharacter();
	const UAnimMontage* Montage = Cast<UAnimMontage>(ActiveSourceAnimation);
	const UAnimInstance* AnimInstance = PlayerCharacter != nullptr && PlayerCharacter->GetMesh() != nullptr
		? PlayerCharacter->GetMesh()->GetAnimInstance()
		: nullptr;
	return Montage != nullptr && AnimInstance != nullptr
		? AnimInstance->Montage_GetPosition(Montage) - NotifyStartMontageTime
		: LastLocalTime;
}

float UADCombatSequenceComponent::ResolveSequenceDurationSeconds() const
{
	const UMovieScene* MovieScene = ActiveSequence != nullptr ? ActiveSequence->GetMovieScene() : nullptr;
	if (MovieScene == nullptr || MovieScene->GetPlaybackRange().IsEmpty())
	{
		return 0.0f;
	}
	const TRange<FFrameNumber> Range = MovieScene->GetPlaybackRange();
	return MovieScene->GetTickResolution().AsSeconds(Range.Size<FFrameNumber>());
}

float UADCombatSequenceComponent::ResolveSequenceDisplayFrameSeconds() const
{
	const UMovieScene* MovieScene = ActiveSequence != nullptr ? ActiveSequence->GetMovieScene() : nullptr;
	return MovieScene != nullptr && MovieScene->GetDisplayRate().AsDecimal() > 0.0
		? static_cast<float>(MovieScene->GetDisplayRate().AsInterval())
		: (1.0f / 30.0f);
}

void UADCombatSequenceComponent::EvaluateSequenceAtLocalTime(float LocalTime)
{
	if (ActiveSequencePlayer == nullptr || ActiveSequence == nullptr)
	{
		return;
	}
	const UMovieScene* MovieScene = ActiveSequence->GetMovieScene();
	if (MovieScene == nullptr || MovieScene->GetPlaybackRange().IsEmpty())
	{
		return;
	}

	const TRange<FFrameNumber> Range = MovieScene->GetPlaybackRange();
	const float SequenceDuration = ResolveSequenceDurationSeconds();
	const float MappedLocalTime = NotifyDuration > UE_SMALL_NUMBER
		? FMath::Clamp(LocalTime / NotifyDuration, 0.0f, 1.0f) * SequenceDuration
		: 0.0f;
	const float SequenceStartSeconds = static_cast<float>(
		MovieScene->GetTickResolution().AsSeconds(Range.GetLowerBoundValue()));
	ActiveSequencePlayer->SetPlaybackPosition(FMovieSceneSequencePlaybackParams(
		SequenceStartSeconds + MappedLocalTime,
		EUpdatePositionMethod::Play));
	AttachSequenceCamerasToOrigin();

	if (bActiveCompensateOwnerTimeDilation)
	{
		AADPlayerCharacter* PlayerCharacter = GetPlayerCharacter();
		const AWorldSettings* WorldSettings = GetWorld() != nullptr ? GetWorld()->GetWorldSettings() : nullptr;
		if (PlayerCharacter != nullptr && WorldSettings != nullptr)
		{
			PlayerCharacter->GetCombatTimeComponent()->UpdateSequenceCompensation(TimeCompensationHandle,
				ResolveCompensatedCustomTimeDilation(1.f, InitialEffectiveTimeDilation,
					WorldSettings->GetEffectiveTimeDilation()));
		}
	}
}

void UADCombatSequenceComponent::AttachSequenceCamerasToOrigin()
{
	if (ActiveSequencePlayer == nullptr || ActiveSequence == nullptr || OriginAnchor == nullptr)
	{
		return;
	}

	const UMovieScene* MovieScene = ActiveSequence->GetMovieScene();
	const UMovieSceneCameraCutTrack* CameraCutTrack = MovieScene != nullptr
		? Cast<UMovieSceneCameraCutTrack>(MovieScene->GetCameraCutTrack())
		: nullptr;
	if (CameraCutTrack == nullptr)
	{
		return;
	}

	for (const UMovieSceneSection* Section : CameraCutTrack->GetAllSections())
	{
		const UMovieSceneCameraCutSection* CameraCutSection = Cast<UMovieSceneCameraCutSection>(Section);
		if (CameraCutSection == nullptr)
		{
			continue;
		}

		for (UObject* BoundObject : ActiveSequencePlayer->GetBoundObjects(CameraCutSection->GetCameraBindingID()))
		{
			ACineCameraActor* CameraActor = Cast<ACineCameraActor>(BoundObject);
			USceneComponent* CameraRoot = CameraActor != nullptr ? CameraActor->GetRootComponent() : nullptr;
			if (CameraRoot == nullptr || CameraRoot->GetAttachParent() == OriginAnchor)
			{
				continue;
			}

			if (CameraRoot->GetAttachParent() != nullptr)
			{
				UE_LOG(LogActionDemo, Warning,
					TEXT("跳过已有父级的 Sequence Camera，避免破坏资产内 Attachment。Camera=%s Parent=%s"),
					*GetNameSafe(CameraActor), *GetNameSafe(CameraRoot->GetAttachParent()));
				continue;
			}

			// Spawnable 首次求值得到的世界变换就是制作时的零原点坐标。
			// KeepRelativeTransform 把它直接变为 Anchor 下的局部关键帧，后续 Sequencer 会持续 SetRelativeTransform。
			if (!CameraRoot->AttachToComponent(OriginAnchor, FAttachmentTransformRules::KeepRelativeTransform))
			{
				UE_LOG(LogActionDemo, Error,
					TEXT("Sequence Camera 挂接运行时原点失败。Camera=%s Origin=%s"),
					*GetNameSafe(CameraActor), *GetNameSafe(OriginAnchor));
			}
		}
	}
}

void UADCombatSequenceComponent::UpdateOriginAnchor()
{
	const AADPlayerCharacter* PlayerCharacter = GetPlayerCharacter();
	if (OriginAnchor != nullptr && PlayerCharacter != nullptr)
	{
		OriginAnchor->SetWorldTransform(ResolveOriginTransform(
			ActiveOriginPolicy,
			InitialOriginTransform,
			ResolveCurrentCharacterOriginTransform()));
	}
}

FTransform UADCombatSequenceComponent::ResolveCurrentCharacterOriginTransform() const
{
	const AADPlayerCharacter* PlayerCharacter = GetPlayerCharacter();
	if (PlayerCharacter == nullptr)
	{
		return FTransform::Identity;
	}

	return FTransform(
		FRotator(0.0f, PlayerCharacter->GetActorRotation().Yaw, 0.0f),
		PlayerCharacter->GetActorLocation());
}

void UADCombatSequenceComponent::ApplyPresentationState()
{
	if (bPresentationStateApplied)
	{
		return;
	}
	AADPlayerCharacter* PlayerCharacter = GetPlayerCharacter();
	if (PlayerCharacter == nullptr)
	{
		return;
	}

	PresentationPlayerController = Cast<APlayerController>(PlayerCharacter->GetController());
	if (bActiveFreezeLookInput)
	{
		PlayerCharacter->SetCombatSequenceLookInputLocked(true);
	}
	if (bActiveIgnoreMovementInput && PresentationPlayerController != nullptr)
	{
		PresentationPlayerController->SetIgnoreMoveInput(true);
	}
	if (bActiveHideCombatHUD)
	{
		if (AADPlayerController* ADPlayerController = Cast<AADPlayerController>(PresentationPlayerController))
		{
			ADPlayerController->SetCombatHUDHiddenByCinematic(true);
		}
	}

	if (bActiveCompensateOwnerTimeDilation)
	{
		TimeCompensationHandle = PlayerCharacter->GetCombatTimeComponent()->AcquireSequenceCompensation();
	}
	if (const AWorldSettings* WorldSettings = GetWorld() != nullptr ? GetWorld()->GetWorldSettings() : nullptr)
	{
		InitialEffectiveTimeDilation = WorldSettings->GetEffectiveTimeDilation();
	}
	bPresentationStateApplied = true;
}

void UADCombatSequenceComponent::RestorePresentationState()
{
	if (!bPresentationStateApplied)
	{
		return;
	}
	if (AADPlayerCharacter* PlayerCharacter = GetPlayerCharacter())
	{
		PlayerCharacter->GetCombatTimeComponent()->ReleaseSequenceCompensation(TimeCompensationHandle);
		TimeCompensationHandle = 0;
		if (bActiveFreezeLookInput)
		{
			PlayerCharacter->SetCombatSequenceLookInputLocked(false);
		}
	}
	if (bActiveIgnoreMovementInput && PresentationPlayerController != nullptr)
	{
		PresentationPlayerController->SetIgnoreMoveInput(false);
	}
	if (bActiveHideCombatHUD)
	{
		if (AADPlayerController* ADPlayerController = Cast<AADPlayerController>(PresentationPlayerController))
		{
			ADPlayerController->SetCombatHUDHiddenByCinematic(false);
		}
	}
	bPresentationStateApplied = false;
}

void UADCombatSequenceComponent::BindOptionalActors()
{
	AADPlayerCharacter* PlayerCharacter = GetPlayerCharacter();
	if (ActiveSequenceActor == nullptr || PlayerCharacter == nullptr)
	{
		return;
	}
	if (!ActiveSequenceActor->FindNamedBindings(HeroBindingTag).IsEmpty())
	{
		ActiveSequenceActor->SetBindingByTag(HeroBindingTag, {PlayerCharacter}, false);
	}
	if (!ActiveSequenceActor->FindNamedBindings(TargetBindingTag).IsEmpty())
	{
		if (UADCombatComponent* CombatComponent = PlayerCharacter->GetCombatComponent())
		{
			if (AADCharacterBase* Target = CombatComponent->GetCurrentActionTargetCharacter())
			{
				ActiveSequenceActor->SetBindingByTag(TargetBindingTag, {Target}, false);
			}
		}
	}
}
