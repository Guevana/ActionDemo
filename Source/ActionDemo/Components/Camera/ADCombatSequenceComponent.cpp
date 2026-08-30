#include "Components/Camera/ADCombatSequenceComponent.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Character/Player/ADPlayerCharacter.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Core/ADLog.h"
#include "DefaultLevelSequenceInstanceData.h"
#include "Engine/World.h"
#include "Game/ADPlayerController.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "LevelSequence.h"
#include "LevelSequenceActor.h"
#include "LevelSequencePlayer.h"
#include "MovieScene.h"
#include "MovieSceneSequencePlaybackSettings.h"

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
	if (!Snapshot.bHasActiveAction || !Snapshot.CurrentActionTag.IsValid()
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

	FRotator OriginRotation(0.0f, PlayerCharacter->GetActorRotation().Yaw, 0.0f);
	if (CombatComponent != nullptr)
	{
		if (const AActor* AttackTarget = CombatComponent->GetCurrentActionTargetCharacter())
		{
			FVector ToTarget = AttackTarget->GetActorLocation() - PlayerCharacter->GetActorLocation();
			ToTarget.Z = 0.0f;
			if (!ToTarget.IsNearlyZero())
			{
				OriginRotation.Yaw = ToTarget.Rotation().Yaw;
			}
		}
	}
	InitialOriginTransform = FTransform(OriginRotation, PlayerCharacter->GetActorLocation());

	if (UWorld* World = GetWorld())
	{
		FActorSpawnParameters SpawnParameters;
		SpawnParameters.ObjectFlags |= RF_Transient;
		SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		OriginAnchor = World->SpawnActor<AActor>(AActor::StaticClass(), InitialOriginTransform, SpawnParameters);
		if (OriginAnchor != nullptr)
		{
			OriginAnchor->SetActorHiddenInGame(true);
			OriginAnchor->SetActorEnableCollision(false);
		}
	}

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

	ActiveSequenceActor->bOverrideInstanceData = true;
	if (UDefaultLevelSequenceInstanceData* InstanceData =
		Cast<UDefaultLevelSequenceInstanceData>(ActiveSequenceActor->DefaultInstanceData))
	{
		InstanceData->TransformOriginActor = OriginAnchor;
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

	if (bRestoreGameplayView && PlayerController != nullptr && PlayerCharacter != nullptr)
	{
		PlayerController->SetViewTarget(PlayerCharacter);
	}

	if (ActiveSequenceActor != nullptr)
	{
		ActiveSequenceActor->Destroy();
	}
	if (OriginAnchor != nullptr)
	{
		OriginAnchor->Destroy();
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

void UADCombatSequenceComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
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

	if (bActiveCompensateOwnerTimeDilation)
	{
		AADPlayerCharacter* PlayerCharacter = GetPlayerCharacter();
		const AWorldSettings* WorldSettings = GetWorld() != nullptr ? GetWorld()->GetWorldSettings() : nullptr;
		if (PlayerCharacter != nullptr && WorldSettings != nullptr)
		{
			PlayerCharacter->CustomTimeDilation = ResolveCompensatedCustomTimeDilation(
				InitialOwnerCustomTimeDilation,
				InitialEffectiveTimeDilation,
				WorldSettings->GetEffectiveTimeDilation());
		}
	}
}

void UADCombatSequenceComponent::UpdateOriginAnchor()
{
	const AADPlayerCharacter* PlayerCharacter = GetPlayerCharacter();
	if (OriginAnchor != nullptr && PlayerCharacter != nullptr)
	{
		OriginAnchor->SetActorTransform(ResolveOriginTransform(
			ActiveOriginPolicy, InitialOriginTransform, PlayerCharacter->GetActorTransform()));
	}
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

	InitialOwnerCustomTimeDilation = PlayerCharacter->CustomTimeDilation;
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
		PlayerCharacter->CustomTimeDilation = InitialOwnerCustomTimeDilation;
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
