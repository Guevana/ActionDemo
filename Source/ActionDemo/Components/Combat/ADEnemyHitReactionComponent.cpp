#include "Components/Combat/ADEnemyHitReactionComponent.h"

#include "AbilitySystem/ADAbilitySystemComponent.h"
#include "AI/ADEnemyAIController.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Character/Base/ADCharacterBase.h"
#include "Character/Enemy/ADEnemyCharacter.h"
#include "Character/Enemy/ADEnemyHitReactionConfigData.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StateTreeComponent.h"
#include "Core/ADLog.h"
#include "Core/Tags/ADGameplayTags.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Navigation/PathFollowingComponent.h"

UADEnemyHitReactionComponent::UADEnemyHitReactionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UADEnemyHitReactionComponent::BeginPlay()
{
	Super::BeginPlay();
	if (AADEnemyCharacter* Enemy = GetEnemyOwner())
	{
		Enemy->LandedDelegate.AddUniqueDynamic(this, &UADEnemyHitReactionComponent::HandleOwnerLanded);
	}
}

void UADEnemyHitReactionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (AADEnemyCharacter* Enemy = GetEnemyOwner())
	{
		Enemy->LandedDelegate.RemoveDynamic(this, &UADEnemyHitReactionComponent::HandleOwnerLanded);
	}
	ResetReactionState();
	Super::EndPlay(EndPlayReason);
}

void UADEnemyHitReactionComponent::TickComponent(
	const float DeltaTime,
	const ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AADEnemyCharacter* Enemy = GetEnemyOwner();
	if (Enemy == nullptr || Enemy->IsDead())
	{
		ResetReactionState();
		return;
	}

	ExpireGroundHitCountIfNeeded();
	if (bActionFrozen)
	{
		FreezeRemaining = FMath::Max(0.0f, FreezeRemaining - FMath::Max(0.0f, DeltaTime));
		if (FreezeRemaining <= 0.0f)
		{
			EndActionFreeze(true);
		}
		return;
	}

	// 组件只记录“已经转为下降”的物理事实；阶段切换必须由 StateTree 消费该事实后执行。
	if (Snapshot.ActivePhase == EADEnemyHitReactionPhase::Airborne)
	{
		if (const UCharacterMovementComponent* Movement = Enemy->GetCharacterMovement();
			Movement != nullptr && Movement->IsFalling() && Movement->Velocity.Z <= 0.0f)
		{
			Snapshot.bReachedFalling = true;
			FallingAirCycleSerial = Snapshot.AirCycleSerial;
		}
	}
	UpdateTickEnabled();
}

void UADEnemyHitReactionComponent::ApplyResolvedHit(const FADResolvedCombatHit& ResolvedHit)
{
	AADEnemyCharacter* Enemy = GetEnemyOwner();
	if (Enemy == nullptr || Enemy->IsDead() || !ResolvedHit.DamageResult.bApplied || ResolvedHit.DamageResult.bKillingBlow)
	{
		return;
	}

	ExpireGroundHitCountIfNeeded();
	const UCharacterMovementComponent* Movement = Enemy->GetCharacterMovement();
	const bool bPhysicallyAirborne = Movement != nullptr && Movement->IsFalling();

	EADEnemyHitReactionRequestType Request = EADEnemyHitReactionRequestType::None;
	if (Snapshot.ActivePhase == EADEnemyHitReactionPhase::GettingUp)
	{
		return;
	}
	if (IsDownedFamily(Snapshot.ActivePhase))
	{
		Request = EADEnemyHitReactionRequestType::DownedHit;
	}
	else if (bPhysicallyAirborne || Snapshot.IsAirPhase())
	{
		Request = EADEnemyHitReactionRequestType::AirHit;
	}
	else if (ResolvedHit.HitData.TargetReaction.bLaunchTarget)
	{
		Snapshot.GroundHitCount = 0;
		GroundHitCountExpiryTime = 0.0;
		Request = EADEnemyHitReactionRequestType::Launch;
	}
	else
	{
		++Snapshot.GroundHitCount;
		GroundHitCountExpiryTime = GetWorld() != nullptr
			? GetWorld()->GetTimeSeconds() + ResolveConfig()->GroundHitCountWindow
			: 0.0;
		if (Snapshot.GroundHitCount >= FMath::Max(1, ResolveConfig()->GroundHitsToKnockDown))
		{
			Snapshot.GroundHitCount = 0;
			GroundHitCountExpiryTime = 0.0;
			Request = EADEnemyHitReactionRequestType::KnockDown;
		}
		else
		{
			Request = EADEnemyHitReactionRequestType::GroundHit;
		}
	}

	PublishRequest(Request, ResolvedHit);
	UpdateHitReactTag();
	UpdateTickEnabled();
}

void UADEnemyHitReactionComponent::PublishRequest(
	const EADEnemyHitReactionRequestType RequestType,
	const FADResolvedCombatHit& ResolvedHit)
{
	if (RequestType == EADEnemyHitReactionRequestType::None)
	{
		return;
	}

	const int32 NewSerial = ++NextRequestSerial;
	const uint64 CurrentFrame = GFrameCounter;
	const bool bKeepHigherPrioritySameFrame = PendingPublishedFrame == CurrentFrame
		&& ADGetEnemyHitReactionRequestPriority(Snapshot.PendingRequestType) > ADGetEnemyHitReactionRequestPriority(RequestType);
	if (bKeepHigherPrioritySameFrame)
	{
		return;
	}

	Snapshot.PendingRequestType = RequestType;
	Snapshot.PendingRequestSerial = NewSerial;
	PendingPublishedFrame = CurrentFrame;
	if (RequestType == EADEnemyHitReactionRequestType::Launch)
	{
		const AADCharacterBase* Source = ResolvedHit.HitData.InstigatorCharacter;
		const float SourceYaw = Source != nullptr ? Source->GetActorRotation().Yaw : GetOwner()->GetActorRotation().Yaw;
		PendingLaunchWorldVelocity = FRotator(0.0f, SourceYaw, 0.0f).RotateVector(
			ResolvedHit.HitData.TargetReaction.LaunchVelocity);
	}
}

bool UADEnemyHitReactionComponent::ClaimPendingRequest(
	const EADEnemyHitReactionRequestType ExpectedType,
	int32& OutReactionSerial)
{
	if (bActionFrozen || Snapshot.PendingRequestType != ExpectedType || ExpectedType == EADEnemyHitReactionRequestType::None)
	{
		return false;
	}
	Snapshot.ActiveReactionSerial = Snapshot.PendingRequestSerial;
	OutReactionSerial = Snapshot.ActiveReactionSerial;
	Snapshot.PendingRequestType = EADEnemyHitReactionRequestType::None;
	Snapshot.PendingRequestSerial = 0;
	if (ExpectedType == EADEnemyHitReactionRequestType::Launch)
	{
		++Snapshot.AirCycleSerial;
		ActiveLaunchWorldVelocity = PendingLaunchWorldVelocity;
		Snapshot.bReachedFalling = false;
		Snapshot.bLanded = false;
		FallingAirCycleSerial = 0;
		LandedAirCycleSerial = 0;
	}
	else if (ExpectedType == EADEnemyHitReactionRequestType::AirHit
		&& (Snapshot.AirCycleSerial <= 0 || Snapshot.bLanded))
	{
		// 非挑飞来源也可能让角色物理离地；首次空中受击必须建立可校验的落地周期。
		++Snapshot.AirCycleSerial;
		Snapshot.bReachedFalling = false;
		Snapshot.bLanded = false;
		FallingAirCycleSerial = 0;
		LandedAirCycleSerial = 0;
	}
	UpdateHitReactTag();
	return true;
}

bool UADEnemyHitReactionComponent::EnterPhase(const EADEnemyHitReactionPhase NewPhase, const int32 ReactionSerial)
{
	if (ReactionSerial <= 0 || ReactionSerial != Snapshot.ActiveReactionSerial)
	{
		return false;
	}
	Snapshot.ActivePhase = NewPhase;
	Snapshot.AnimationSignal = EADEnemyHitReactionAnimationSignal::None;
	AnimationSignalReactionSerial = 0;
	UpdateHitReactTag();
	UpdateTickEnabled();
	return true;
}

bool UADEnemyHitReactionComponent::ClearPhase(const int32 ReactionSerial)
{
	if (ReactionSerial <= 0 || ReactionSerial != Snapshot.ActiveReactionSerial)
	{
		return false;
	}
	StopReactionMontageSession(0.05f);
	Snapshot.ActivePhase = EADEnemyHitReactionPhase::None;
	Snapshot.ActiveReactionSerial = 0;
	Snapshot.AnimationSignal = EADEnemyHitReactionAnimationSignal::None;
	AnimationSignalReactionSerial = 0;
	ExpectedMontage = nullptr;
	ExpectedMontageInstanceId = INDEX_NONE;
	ExpectedAnimationReactionSerial = 0;
	ExpectedAnimationSection = NAME_None;
	ExpectedAnimationSignal = EADEnemyHitReactionAnimationSignal::None;
	UpdateHitReactTag();
	UpdateTickEnabled();
	return true;
}

bool UADEnemyHitReactionComponent::BeginReactionMontageSection(
	const FName SectionName,
	const int32 ReactionSerial,
	const bool bForceNewInstance)
{
	AADEnemyCharacter* Enemy = GetEnemyOwner();
	const UADEnemyHitReactionConfigData* Config = ResolveConfig();
	UAnimMontage* Montage = Config != nullptr ? Config->ReactionMontage : nullptr;
	UAnimInstance* AnimInstance = Enemy != nullptr && Enemy->GetMesh() != nullptr
		? Enemy->GetMesh()->GetAnimInstance()
		: nullptr;
	const int32 SectionIndex = Montage != nullptr ? Montage->GetSectionIndex(SectionName) : INDEX_NONE;
	if (bActionFrozen || ReactionSerial <= 0 || ReactionSerial != Snapshot.ActiveReactionSerial
		|| SectionName.IsNone() || SectionIndex == INDEX_NONE || AnimInstance == nullptr)
	{
		UE_LOG(LogActionDemo, Error,
			TEXT("[ActionDemo] Cannot begin enemy reaction Montage Section. Owner=%s Montage=%s Section=%s Serial=%d ActiveSerial=%d Frozen=%d AnimInstance=%s SectionIndex=%d"),
			*GetNameSafe(GetOwner()), *GetNameSafe(Montage), *SectionName.ToString(), ReactionSerial,
			Snapshot.ActiveReactionSerial, bActionFrozen, *GetNameSafe(AnimInstance), SectionIndex);
		return false;
	}

	const USkeletalMesh* SkeletalMesh = Enemy->GetMesh()->GetSkeletalMeshAsset();
	const USkeleton* MeshSkeleton = SkeletalMesh != nullptr ? SkeletalMesh->GetSkeleton() : nullptr;
	if (Montage->GetSkeleton() == nullptr || MeshSkeleton == nullptr || Montage->GetSkeleton() != MeshSkeleton)
	{
		UE_LOG(LogActionDemo, Error,
			TEXT("[ActionDemo] Cannot play enemy reaction Montage with an incompatible Skeleton. Owner=%s Montage=%s MontageSkeleton=%s MeshSkeleton=%s"),
			*GetNameSafe(GetOwner()), *GetNameSafe(Montage), *GetNameSafe(Montage->GetSkeleton()),
			*GetNameSafe(MeshSkeleton));
		return false;
	}

	if (bForceNewInstance)
	{
		StopReactionMontageSession(0.05f);
		if (AnimInstance->Montage_Play(Montage) <= 0.0f)
		{
			UE_LOG(LogActionDemo, Error,
				TEXT("[ActionDemo] AnimInstance rejected enemy reaction Montage. Owner=%s Montage=%s Section=%s"),
				*GetNameSafe(GetOwner()), *GetNameSafe(Montage), *SectionName.ToString());
			return false;
		}
		FAnimMontageInstance* Instance = AnimInstance->GetActiveInstanceForMontage(Montage);
		if (Instance == nullptr)
		{
			return false;
		}
		ActiveReactionMontage = Montage;
		ActiveReactionMontageInstanceId = Instance->GetInstanceID();
		ActiveReactionMontageSerial = ReactionSerial;
		ActiveReactionSection = NAME_None;
	}
	else
	{
		FAnimMontageInstance* Instance = AnimInstance->GetActiveInstanceForMontage(Montage);
		if (ActiveReactionMontage != Montage || ActiveReactionMontageSerial != ReactionSerial
			|| Instance == nullptr || Instance->GetInstanceID() != ActiveReactionMontageInstanceId)
		{
			UE_LOG(LogActionDemo, Error,
				TEXT("[ActionDemo] Cannot reuse enemy reaction Montage Session. Owner=%s RequestedMontage=%s ActiveMontage=%s RequestedSerial=%d SessionSerial=%d RequestedSection=%s ActiveSection=%s Instance=%d ExpectedInstance=%d"),
				*GetNameSafe(GetOwner()), *GetNameSafe(Montage), *GetNameSafe(ActiveReactionMontage), ReactionSerial,
				ActiveReactionMontageSerial, *SectionName.ToString(), *ActiveReactionSection.ToString(),
				Instance != nullptr ? Instance->GetInstanceID() : INDEX_NONE, ActiveReactionMontageInstanceId);
			return false;
		}
	}

	// 相同 Hold Section 的纯阶段变化必须保持当前位置，避免重新起播造成抽搐。
	if (bForceNewInstance || ActiveReactionSection != SectionName)
	{
		AnimInstance->Montage_JumpToSection(SectionName, Montage);
		AnimInstance->Montage_SetPosition(Montage, Montage->CompositeSections[SectionIndex].GetTime());
		if (AnimInstance->Montage_GetCurrentSection(Montage) != SectionName)
		{
			UE_LOG(LogActionDemo, Error,
				TEXT("[ActionDemo] Enemy reaction Montage did not enter requested Section. Owner=%s Montage=%s Requested=%s Actual=%s Serial=%d"),
				*GetNameSafe(GetOwner()), *GetNameSafe(Montage), *SectionName.ToString(),
				*AnimInstance->Montage_GetCurrentSection(Montage).ToString(), ReactionSerial);
			StopReactionMontageSession(0.05f);
			return false;
		}
		ActiveReactionSection = SectionName;
	}
	return true;
}

void UADEnemyHitReactionComponent::StopReactionMontageSession(const float BlendOutTime)
{
	if (AADEnemyCharacter* Enemy = GetEnemyOwner(); Enemy != nullptr && Enemy->GetMesh() != nullptr)
	{
		if (UAnimInstance* AnimInstance = Enemy->GetMesh()->GetAnimInstance();
			AnimInstance != nullptr && ActiveReactionMontage != nullptr)
		{
			const FAnimMontageInstance* Instance = AnimInstance->GetActiveInstanceForMontage(ActiveReactionMontage);
			if (Instance != nullptr && Instance->GetInstanceID() == ActiveReactionMontageInstanceId)
			{
				AnimInstance->Montage_Stop(FMath::Max(0.0f, BlendOutTime), ActiveReactionMontage);
			}
		}
	}
	ActiveReactionMontage = nullptr;
	ActiveReactionMontageInstanceId = INDEX_NONE;
	ActiveReactionMontageSerial = 0;
	ActiveReactionSection = NAME_None;
	ExpectedMontage = nullptr;
	ExpectedMontageInstanceId = INDEX_NONE;
	ExpectedAnimationReactionSerial = 0;
	ExpectedAnimationSection = NAME_None;
	ExpectedAnimationSignal = EADEnemyHitReactionAnimationSignal::None;
}

bool UADEnemyHitReactionComponent::HasReactionMontageSectionReachedEnd(
	const FName SectionName,
	const int32 ReactionSerial) const
{
	const AADEnemyCharacter* Enemy = GetEnemyOwner();
	const UAnimInstance* AnimInstance = Enemy != nullptr && Enemy->GetMesh() != nullptr
		? Enemy->GetMesh()->GetAnimInstance()
		: nullptr;
	if (AnimInstance == nullptr || ActiveReactionMontage == nullptr || ActiveReactionSection != SectionName
		|| ActiveReactionMontageSerial != ReactionSerial)
	{
		return false;
	}
	const FAnimMontageInstance* Instance = AnimInstance->GetActiveInstanceForMontage(ActiveReactionMontage);
	if (Instance == nullptr || Instance->GetInstanceID() != ActiveReactionMontageInstanceId)
	{
		return false;
	}
	const int32 SectionIndex = ActiveReactionMontage->GetSectionIndex(SectionName);
	float SectionStart = 0.0f;
	float SectionEnd = 0.0f;
	if (SectionIndex == INDEX_NONE)
	{
		return false;
	}
	ActiveReactionMontage->GetSectionStartAndEndTime(SectionIndex, SectionStart, SectionEnd);
	return AnimInstance->Montage_GetPosition(ActiveReactionMontage) >= SectionEnd - KINDA_SMALL_NUMBER;
}

FName UADEnemyHitReactionComponent::GetSectionForPhase(const EADEnemyHitReactionPhase Phase) const
{
	const UADEnemyHitReactionConfigData* Config = ResolveConfig();
	if (Config == nullptr)
	{
		return NAME_None;
	}
	switch (Phase)
	{
	case EADEnemyHitReactionPhase::GroundHit: return Config->GroundHitSection;
	case EADEnemyHitReactionPhase::Airborne:
	case EADEnemyHitReactionPhase::AirSuspended:
	case EADEnemyHitReactionPhase::Falling: return Config->AirHoldSection;
	case EADEnemyHitReactionPhase::AirHit: return Config->AirHitSection;
	case EADEnemyHitReactionPhase::LandingDown: return Config->LandingDownSection;
	case EADEnemyHitReactionPhase::Downed: return Config->DownedHoldSection;
	case EADEnemyHitReactionPhase::DownedHit: return Config->DownedHitSection;
	case EADEnemyHitReactionPhase::GettingUp: return Config->GetUpSection;
	default: return NAME_None;
	}
}

void UADEnemyHitReactionComponent::ApplyActiveLaunch()
{
	if (AADEnemyCharacter* Enemy = GetEnemyOwner(); Enemy != nullptr && !bActionFrozen)
	{
		Enemy->LaunchCharacter(ActiveLaunchWorldVelocity, true, true);
	}
}

void UADEnemyHitReactionComponent::HoldInAir()
{
	if (AADEnemyCharacter* Enemy = GetEnemyOwner(); Enemy != nullptr && !bActionFrozen)
	{
		if (UCharacterMovementComponent* Movement = Enemy->GetCharacterMovement())
		{
			Movement->StopMovementImmediately();
			Movement->SetMovementMode(MOVE_Flying);
		}
	}
}

void UADEnemyHitReactionComponent::RestoreFalling()
{
	if (AADEnemyCharacter* Enemy = GetEnemyOwner(); Enemy != nullptr && !bActionFrozen)
	{
		if (UCharacterMovementComponent* Movement = Enemy->GetCharacterMovement())
		{
			Movement->SetMovementMode(MOVE_Falling);
		}
	}
}

void UADEnemyHitReactionComponent::StopCombatAndMovement()
{
	AADEnemyCharacter* Enemy = GetEnemyOwner();
	if (Enemy == nullptr)
	{
		return;
	}
	if (UADAbilitySystemComponent* ASC = Enemy->GetADAbilitySystemComponent())
	{
		ASC->CancelActiveAttackAbilities();
	}
	if (UCharacterMovementComponent* Movement = Enemy->GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
	}
	if (AController* Controller = Enemy->GetController())
	{
		Controller->StopMovement();
	}
}

bool UADEnemyHitReactionComponent::RegisterExpectedAnimationSignal(
	const FName ExpectedSection,
	const int32 ReactionSerial,
	const EADEnemyHitReactionAnimationSignal ExpectedSignal)
{
	if (ActiveReactionMontage == nullptr || ActiveReactionMontageInstanceId == INDEX_NONE
		|| ExpectedSection.IsNone() || ExpectedSection != ActiveReactionSection
		|| ReactionSerial != Snapshot.ActiveReactionSerial || ReactionSerial != ActiveReactionMontageSerial
		|| ExpectedSignal == EADEnemyHitReactionAnimationSignal::None)
	{
		return false;
	}
	ExpectedMontage = ActiveReactionMontage;
	ExpectedMontageInstanceId = ActiveReactionMontageInstanceId;
	ExpectedAnimationReactionSerial = ReactionSerial;
	ExpectedAnimationSection = ExpectedSection;
	ExpectedAnimationSignal = ExpectedSignal;
	Snapshot.AnimationSignal = EADEnemyHitReactionAnimationSignal::None;
	AnimationSignalReactionSerial = 0;
	return true;
}

void UADEnemyHitReactionComponent::HandleAnimationSignal(
	const EADEnemyHitReactionAnimationSignal Signal,
	UAnimMontage* SourceMontage,
	const int32 MontageInstanceId)
{
	const AADEnemyCharacter* Enemy = GetEnemyOwner();
	const UAnimInstance* AnimInstance = Enemy != nullptr && Enemy->GetMesh() != nullptr
		? Enemy->GetMesh()->GetAnimInstance()
		: nullptr;
	const FName CurrentSection = AnimInstance != nullptr && SourceMontage != nullptr
		? AnimInstance->Montage_GetCurrentSection(SourceMontage)
		: NAME_None;
	if (Signal != ExpectedAnimationSignal || SourceMontage != ExpectedMontage
		|| MontageInstanceId != ExpectedMontageInstanceId
		|| ExpectedAnimationReactionSerial != Snapshot.ActiveReactionSerial
		|| ExpectedAnimationSection != ActiveReactionSection || CurrentSection != ExpectedAnimationSection)
	{
		UE_LOG(LogActionDemo, Verbose,
			TEXT("[ActionDemo] Ignored stale enemy reaction notify. Owner=%s Signal=%d Montage=%s Instance=%d ActiveSerial=%d"),
			*GetNameSafe(GetOwner()), static_cast<int32>(Signal), *GetNameSafe(SourceMontage), MontageInstanceId,
			Snapshot.ActiveReactionSerial);
		return;
	}
	Snapshot.AnimationSignal = Signal;
	AnimationSignalReactionSerial = Snapshot.ActiveReactionSerial;
}

bool UADEnemyHitReactionComponent::HasMatchingAnimationSignal(
	const int32 ReactionSerial,
	const EADEnemyHitReactionAnimationSignal Signal) const
{
	return ReactionSerial == AnimationSignalReactionSerial && Signal == Snapshot.AnimationSignal;
}

bool UADEnemyHitReactionComponent::HasReachedFalling(const int32 AirCycle) const
{
	return Snapshot.bReachedFalling && AirCycle > 0 && AirCycle == FallingAirCycleSerial;
}

bool UADEnemyHitReactionComponent::HasLanded(const int32 AirCycle) const
{
	return Snapshot.bLanded && AirCycle > 0 && AirCycle == LandedAirCycleSerial;
}

void UADEnemyHitReactionComponent::ClearAnimationExpectation(const int32 ReactionSerial)
{
	if (ReactionSerial != ExpectedAnimationReactionSerial)
	{
		return;
	}
	ExpectedMontage = nullptr;
	ExpectedMontageInstanceId = INDEX_NONE;
	ExpectedAnimationReactionSerial = 0;
	ExpectedAnimationSection = NAME_None;
	ExpectedAnimationSignal = EADEnemyHitReactionAnimationSignal::None;
}

void UADEnemyHitReactionComponent::FreezeCurrentAction(const float Duration)
{
	AADEnemyCharacter* Enemy = GetEnemyOwner();
	if (Enemy == nullptr || Enemy->IsDead() || Duration <= 0.0f)
	{
		return;
	}
	if (bActionFrozen)
	{
		FreezeRemaining = ResolveExtendedFreezeRemaining(FreezeRemaining, Duration);
		return;
	}

	bActionFrozen = true;
	Snapshot.bActionFrozen = true;
	FreezeRemaining = Duration;
	if (UCharacterMovementComponent* Movement = Enemy->GetCharacterMovement())
	{
		SavedMovementMode = Movement->MovementMode;
		SavedCustomMovementMode = Movement->CustomMovementMode;
		SavedVelocity = Movement->Velocity;
		Movement->StopMovementImmediately();
		Movement->DisableMovement();
	}
	if (UAnimInstance* AnimInstance = Enemy->GetMesh() != nullptr ? Enemy->GetMesh()->GetAnimInstance() : nullptr)
	{
		PausedMontage = AnimInstance->GetCurrentActiveMontage();
		if (PausedMontage != nullptr)
		{
			AnimInstance->Montage_Pause(PausedMontage);
		}
	}
	if (AADEnemyAIController* Controller = Cast<AADEnemyAIController>(Enemy->GetController()))
	{
		if (UStateTreeComponent* StateTree = Controller->GetCombatStateTreeComponent())
		{
			bStateTreeTickWasEnabled = StateTree->IsComponentTickEnabled();
			StateTree->SetComponentTickEnabled(false);
		}
		if (UPathFollowingComponent* Path = Controller->GetPathFollowingComponent())
		{
			bPathFollowingPaused = Path->GetStatus() == EPathFollowingStatus::Moving;
			if (bPathFollowingPaused)
			{
				Path->PauseMove(FAIRequestID::CurrentRequest, EPathFollowingVelocityMode::Keep);
			}
		}
	}
	UpdateHitReactTag();
	UpdateTickEnabled();
}

void UADEnemyHitReactionComponent::EndActionFreeze(const bool bRestoreState)
{
	if (!bActionFrozen)
	{
		return;
	}
	AADEnemyCharacter* Enemy = GetEnemyOwner();
	bActionFrozen = false;
	Snapshot.bActionFrozen = false;
	FreezeRemaining = 0.0f;
	if (bRestoreState && Enemy != nullptr && !Enemy->IsDead())
	{
		if (UCharacterMovementComponent* Movement = Enemy->GetCharacterMovement())
		{
			Movement->SetMovementMode(SavedMovementMode, SavedCustomMovementMode);
			Movement->Velocity = SavedVelocity;
		}
		if (UAnimInstance* AnimInstance = Enemy->GetMesh() != nullptr ? Enemy->GetMesh()->GetAnimInstance() : nullptr;
			AnimInstance != nullptr && PausedMontage != nullptr && AnimInstance->Montage_IsActive(PausedMontage))
		{
			AnimInstance->Montage_Resume(PausedMontage);
		}
		if (AADEnemyAIController* Controller = Cast<AADEnemyAIController>(Enemy->GetController()))
		{
			if (UStateTreeComponent* StateTree = Controller->GetCombatStateTreeComponent(); StateTree != nullptr && bStateTreeTickWasEnabled)
			{
				StateTree->SetComponentTickEnabled(true);
			}
			if (bPathFollowingPaused)
			{
				if (UPathFollowingComponent* Path = Controller->GetPathFollowingComponent())
				{
					Path->ResumeMove(FAIRequestID::CurrentRequest);
				}
			}
		}
	}
	PausedMontage = nullptr;
	bStateTreeTickWasEnabled = false;
	bPathFollowingPaused = false;
	UpdateHitReactTag();
	UpdateTickEnabled();
}

void UADEnemyHitReactionComponent::ResetReactionState()
{
	EndActionFreeze(false);
	StopReactionMontageSession(0.0f);
	Snapshot = FADEnemyHitReactionSnapshot();
	GroundHitCountExpiryTime = 0.0;
	PendingLaunchWorldVelocity = FVector::ZeroVector;
	ActiveLaunchWorldVelocity = FVector::ZeroVector;
	FallingAirCycleSerial = 0;
	LandedAirCycleSerial = 0;
	AnimationSignalReactionSerial = 0;
	ExpectedMontage = nullptr;
	ExpectedMontageInstanceId = INDEX_NONE;
	ExpectedAnimationReactionSerial = 0;
	ExpectedAnimationSection = NAME_None;
	ExpectedAnimationSignal = EADEnemyHitReactionAnimationSignal::None;
	UpdateHitReactTag();
	SetComponentTickEnabled(false);
}

FADEnemyHitReactionSnapshot UADEnemyHitReactionComponent::GetReactionSnapshot() const
{
	return Snapshot;
}

void UADEnemyHitReactionComponent::Configure(UADEnemyHitReactionConfigData* InConfig)
{
	ReactionConfig = InConfig;
}

void UADEnemyHitReactionComponent::HandleOwnerLanded(const FHitResult& Hit)
{
	if (Snapshot.IsAirPhase() && Snapshot.AirCycleSerial > 0)
	{
		Snapshot.bLanded = true;
		LandedAirCycleSerial = Snapshot.AirCycleSerial;
		UpdateTickEnabled();
	}
}

const UADEnemyHitReactionConfigData* UADEnemyHitReactionComponent::ResolveConfig() const
{
	return ReactionConfig != nullptr ? ReactionConfig.Get() : GetDefault<UADEnemyHitReactionConfigData>();
}

AADEnemyCharacter* UADEnemyHitReactionComponent::GetEnemyOwner() const
{
	return Cast<AADEnemyCharacter>(GetOwner());
}

void UADEnemyHitReactionComponent::ExpireGroundHitCountIfNeeded()
{
	if (Snapshot.GroundHitCount > 0 && GroundHitCountExpiryTime > 0.0 && GetWorld() != nullptr
		&& GetWorld()->GetTimeSeconds() >= GroundHitCountExpiryTime)
	{
		Snapshot.GroundHitCount = 0;
		GroundHitCountExpiryTime = 0.0;
	}
}

void UADEnemyHitReactionComponent::UpdateHitReactTag()
{
	AADEnemyCharacter* Enemy = GetEnemyOwner();
	UADAbilitySystemComponent* ASC = Enemy != nullptr ? Enemy->GetADAbilitySystemComponent() : nullptr;
	if (ASC == nullptr)
	{
		return;
	}
	const bool bShouldHaveTag = Snapshot.HasReactionWork() || bActionFrozen;
	if (bShouldHaveTag && !bHitReactTagApplied)
	{
		ASC->AddLooseGameplayTag(ADGameplayTags::State_Hit_React);
		bHitReactTagApplied = true;
	}
	else if (!bShouldHaveTag && bHitReactTagApplied)
	{
		ASC->RemoveLooseGameplayTag(ADGameplayTags::State_Hit_React);
		bHitReactTagApplied = false;
	}
}

void UADEnemyHitReactionComponent::UpdateTickEnabled()
{
	SetComponentTickEnabled(bActionFrozen || Snapshot.GroundHitCount > 0
		|| Snapshot.ActivePhase == EADEnemyHitReactionPhase::Airborne);
}

bool UADEnemyHitReactionComponent::IsDownedFamily(const EADEnemyHitReactionPhase Phase)
{
	return Phase == EADEnemyHitReactionPhase::LandingDown
		|| Phase == EADEnemyHitReactionPhase::Downed
		|| Phase == EADEnemyHitReactionPhase::DownedHit;
}
