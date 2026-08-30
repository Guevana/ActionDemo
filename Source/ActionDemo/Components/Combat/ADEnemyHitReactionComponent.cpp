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

	if (bActionFrozen)
	{
		FreezeRemaining = FMath::Max(0.0f, FreezeRemaining - FMath::Max(0.0f, DeltaTime));
		if (FreezeRemaining <= 0.0f)
		{
			EndActionFreeze(true);
		}
		return;
	}

	TickGroundCountWindow(DeltaTime);
	if (Snapshot.ActiveMode == EADEnemyHitReactionMode::Ground)
	{
		TickGroundReaction(DeltaTime);
	}
	else if (Snapshot.ActiveMode == EADEnemyHitReactionMode::Air)
	{
		TickAirReaction(DeltaTime);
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

	const bool bGroundProtected = Snapshot.ActiveMode == EADEnemyHitReactionMode::Ground
		&& Snapshot.ActiveStep != EADEnemyHitReactionStep::GroundHit;
	const bool bAirProtected = Snapshot.ActiveMode == EADEnemyHitReactionMode::Air
		&& (Snapshot.ActiveStep == EADEnemyHitReactionStep::AirLanding
			|| Snapshot.ActiveStep == EADEnemyHitReactionStep::AirGroundedWait
			|| Snapshot.ActiveStep == EADEnemyHitReactionStep::AirGetUp);
	if (bGroundProtected || bAirProtected)
	{
		return;
	}

	const UCharacterMovementComponent* Movement = Enemy->GetCharacterMovement();
	const bool bAlreadyInAir = Snapshot.ActiveMode == EADEnemyHitReactionMode::Air
		|| (Movement != nullptr && Movement->IsFalling());
	const bool bLaunch = ResolvedHit.HitData.TargetReaction.bLaunchTarget;

	if (bAlreadyInAir)
	{
		StartAirHit(ResolvedHit, false);
	}
	else if (bLaunch)
	{
		Snapshot.GroundHitCount = 0;
		GroundCountRemaining = 0.0f;
		StartAirHit(ResolvedHit, true);
	}
	else
	{
		const UADEnemyHitReactionConfigData* Config = ResolveConfig();
		++Snapshot.GroundHitCount;
		GroundCountRemaining = FMath::Max(0.0f, Config->GroundHitCountWindow);
		const bool bKnockDown = Snapshot.GroundHitCount >= FMath::Max(1, Config->GroundHitsToKnockDown);
		if (bKnockDown)
		{
			Snapshot.GroundHitCount = 0;
			GroundCountRemaining = 0.0f;
		}
		StartGroundHit(bKnockDown);
	}

	UpdateHitReactTag();
	UpdateTickEnabled();
}

void UADEnemyHitReactionComponent::StartGroundHit(const bool bWillKnockDown)
{
	StopCombatAndMovement();
	++NextReactionSerial;
	Snapshot.ActiveMode = EADEnemyHitReactionMode::Ground;
	Snapshot.ActiveStep = EADEnemyHitReactionStep::GroundHit;
	Snapshot.ReactionSerial = NextReactionSerial;
	bGroundHitWillKnockDown = bWillKnockDown;
	bLoggedAnimationFailure = false;

	const UADEnemyHitReactionConfigData* Config = ResolveConfig();
	if (bActionFrozen)
	{
		// 冻结中只更新最新事实，解冻后才创建新的 Montage Instance。
		StopReactionMontage(0.0f);
		bReactionChangedDuringFreeze = true;
		return;
	}
	if (!PlayReactionSection(Config->GroundReactionMontage, Config->GroundHitSection, true))
	{
		if (bGroundHitWillKnockDown)
		{
			EnterGroundLanding();
		}
		else
		{
			CompleteReaction();
		}
		return;
	}

	if (bGroundHitWillKnockDown)
	{
		if (AADEnemyCharacter* Enemy = GetEnemyOwner(); Enemy != nullptr && Enemy->GetMesh() != nullptr)
		{
			if (UAnimInstance* AnimInstance = Enemy->GetMesh()->GetAnimInstance())
			{
				AnimInstance->Montage_SetNextSection(
					Config->GroundHitSection, Config->LandingDownSection, Config->GroundReactionMontage);
			}
		}
	}
}

void UADEnemyHitReactionComponent::StartAirHit(
	const FADResolvedCombatHit& ResolvedHit,
	const bool bInitialLaunch)
{
	StopCombatAndMovement();
	++NextReactionSerial;
	Snapshot.ActiveMode = EADEnemyHitReactionMode::Air;
	// 初次上挑由 CharacterMovement 立即做重力抛物线；只有后续空中命中才进入定时滞空。
	Snapshot.ActiveStep = bInitialLaunch
		? EADEnemyHitReactionStep::AirFalling
		: EADEnemyHitReactionStep::AirHit;
	Snapshot.ReactionSerial = NextReactionSerial;
	StepRemaining = bInitialLaunch ? 0.0f : FMath::Max(0.0f, ResolveConfig()->AirHitHoldDuration);
	bGroundHitWillKnockDown = false;
	bLoggedAnimationFailure = false;

	FVector AirVelocity = FVector::ZeroVector;
	if (bInitialLaunch)
	{
		const AADCharacterBase* Source = ResolvedHit.HitData.InstigatorCharacter;
		const float SourceYaw = Source != nullptr
			? Source->GetActorRotation().Yaw
			: GetOwner()->GetActorRotation().Yaw;
		AirVelocity = FRotator(0.0f, SourceYaw, 0.0f).RotateVector(
			ResolvedHit.HitData.TargetReaction.LaunchVelocity);
	}
	if (bActionFrozen)
	{
		StopReactionMontage(0.0f);
		bReactionChangedDuringFreeze = true;
		FrozenAirVelocity = AirVelocity;
		return;
	}

	if (AADEnemyCharacter* Enemy = GetEnemyOwner())
	{
		if (UCharacterMovementComponent* Movement = Enemy->GetCharacterMovement())
		{
			if (bInitialLaunch)
			{
				Enemy->LaunchCharacter(AirVelocity, true, true);
			}
			else
			{
				Movement->SetMovementMode(MOVE_Flying);
				Movement->Velocity = FVector::ZeroVector;
			}
		}
	}

	const UADEnemyHitReactionConfigData* Config = ResolveConfig();
	PlayReactionSection(Config->AirReactionMontage, Config->AirHitSection, true);
}

void UADEnemyHitReactionComponent::TickGroundReaction(const float DeltaTime)
{
	const UADEnemyHitReactionConfigData* Config = ResolveConfig();
	switch (Snapshot.ActiveStep)
	{
	case EADEnemyHitReactionStep::GroundHit:
		if (bGroundHitWillKnockDown)
		{
			if (IsMontageSessionValid())
			{
				const FName Current = GetEnemyOwner()->GetMesh()->GetAnimInstance()->Montage_GetCurrentSection(ActiveReactionMontage);
				if (Current == Config->LandingDownSection)
				{
					Snapshot.ActiveStep = EADEnemyHitReactionStep::GroundLanding;
					ActiveSection = Config->LandingDownSection;
				}
				else if (Current == Config->DownHoldSection)
				{
					EnterGroundDown();
				}
				else if (HasActiveSectionReachedEnd(Config->GroundHitSection))
				{
					EnterGroundLanding();
				}
			}
			else
			{
				EnterGroundLanding();
			}
		}
		else if (!IsMontageSessionValid() || HasActiveSectionReachedEnd(Config->GroundHitSection))
		{
			CompleteReaction();
		}
		break;

	case EADEnemyHitReactionStep::GroundLanding:
		if (IsMontageSessionValid())
		{
			const FName Current = GetEnemyOwner()->GetMesh()->GetAnimInstance()->Montage_GetCurrentSection(ActiveReactionMontage);
			if (Current == Config->DownHoldSection)
			{
				EnterGroundDown();
			}
			else if (HasActiveSectionReachedEnd(Config->LandingDownSection))
			{
				EnterGroundDown();
			}
		}
		else
		{
			EnterGroundDown();
		}
		break;

	case EADEnemyHitReactionStep::GroundDown:
		StepRemaining = FMath::Max(0.0f, StepRemaining - FMath::Max(0.0f, DeltaTime));
		if (StepRemaining <= 0.0f)
		{
			EnterGroundGetUp();
		}
		break;

	case EADEnemyHitReactionStep::GroundGetUp:
		if (!IsMontageSessionValid() || HasActiveSectionReachedEnd(Config->GroundGetUpSection))
		{
			CompleteReaction();
		}
		break;

	default:
		CompleteReaction();
		break;
	}
}

void UADEnemyHitReactionComponent::TickAirReaction(const float DeltaTime)
{
	const UADEnemyHitReactionConfigData* Config = ResolveConfig();
	switch (Snapshot.ActiveStep)
	{
	case EADEnemyHitReactionStep::AirHit:
		StepRemaining = FMath::Max(0.0f, StepRemaining - FMath::Max(0.0f, DeltaTime));
		if (StepRemaining <= 0.0f)
		{
			EnterAirFalling();
		}
		break;

	case EADEnemyHitReactionStep::AirGroundedWait:
		StepRemaining = FMath::Max(0.0f, StepRemaining - FMath::Max(0.0f, DeltaTime));
		if (StepRemaining <= 0.0f)
		{
			EnterAirGetUp();
		}
		break;

	case EADEnemyHitReactionStep::AirGetUp:
		if (!IsMontageSessionValid() || HasActiveSectionReachedEnd(Config->AirGetUpSection))
		{
			CompleteReaction();
		}
		break;

	case EADEnemyHitReactionStep::AirFalling:
		// 初次上挑可先完整播放 AirHit；动作结束后仅切换姿势，不改变重力轨迹。
		if (IsMontageSessionValid() && ActiveSection == Config->AirHitSection
			&& HasActiveSectionReachedEnd(Config->AirHitSection))
		{
			JumpReactionSection(Config->AirHoldSection);
		}
		else if (ActiveReactionMontage != nullptr && !IsMontageSessionValid())
		{
			LogAnimationFailureOnce(TEXT("Air Montage was stopped while falling"),
				ActiveReactionMontage, ActiveSection);
			StopReactionMontage(0.0f);
		}
		break;

	case EADEnemyHitReactionStep::AirLanding:
		if (IsMontageSessionValid())
		{
			const FName Current = GetEnemyOwner()->GetMesh()->GetAnimInstance()->Montage_GetCurrentSection(ActiveReactionMontage);
			if (Current == Config->DownHoldSection
				|| HasActiveSectionReachedEnd(Config->LandingDownSection))
			{
				EnterAirGroundedWait();
			}
		}
		else
		{
			EnterAirGroundedWait();
		}
		break;

	default:
		CompleteReaction();
		break;
	}
}

void UADEnemyHitReactionComponent::EnterGroundLanding()
{
	Snapshot.ActiveStep = EADEnemyHitReactionStep::GroundLanding;
	const UADEnemyHitReactionConfigData* Config = ResolveConfig();
	if (!JumpReactionSection(Config->LandingDownSection))
	{
		EnterGroundDown();
	}
}

void UADEnemyHitReactionComponent::EnterGroundDown()
{
	Snapshot.ActiveStep = EADEnemyHitReactionStep::GroundDown;
	StepRemaining = FMath::Max(0.0f, ResolveConfig()->GroundDownDuration);
	const UADEnemyHitReactionConfigData* Config = ResolveConfig();
	const AADEnemyCharacter* Enemy = GetEnemyOwner();
	const UAnimInstance* AnimInstance = Enemy != nullptr && Enemy->GetMesh() != nullptr
		? Enemy->GetMesh()->GetAnimInstance()
		: nullptr;
	if (IsMontageSessionValid() && AnimInstance != nullptr
		&& AnimInstance->Montage_GetCurrentSection(ActiveReactionMontage) == Config->DownHoldSection)
	{
		// LandingDown 自然进入 Hold 时保留当前位置，避免重新跳段造成首帧抽动。
		ActiveSection = Config->DownHoldSection;
	}
	else
	{
		JumpReactionSection(Config->DownHoldSection);
	}
}

void UADEnemyHitReactionComponent::EnterGroundGetUp()
{
	Snapshot.ActiveStep = EADEnemyHitReactionStep::GroundGetUp;
	if (!JumpReactionSection(ResolveConfig()->GroundGetUpSection))
	{
		CompleteReaction();
	}
}

void UADEnemyHitReactionComponent::EnterAirFalling()
{
	Snapshot.ActiveStep = EADEnemyHitReactionStep::AirFalling;
	JumpReactionSection(ResolveConfig()->AirHoldSection);
	if (AADEnemyCharacter* Enemy = GetEnemyOwner())
	{
		if (UCharacterMovementComponent* Movement = Enemy->GetCharacterMovement())
		{
			Movement->SetMovementMode(MOVE_Falling);
		}
	}
}

void UADEnemyHitReactionComponent::EnterAirGroundedWait()
{
	Snapshot.ActiveStep = EADEnemyHitReactionStep::AirGroundedWait;
	StepRemaining = FMath::Max(0.0f, ResolveConfig()->AirLandedGetUpDelay);
	const UADEnemyHitReactionConfigData* Config = ResolveConfig();
	const AADEnemyCharacter* Enemy = GetEnemyOwner();
	const UAnimInstance* AnimInstance = Enemy != nullptr && Enemy->GetMesh() != nullptr
		? Enemy->GetMesh()->GetAnimInstance()
		: nullptr;
	if (IsMontageSessionValid() && AnimInstance != nullptr
		&& AnimInstance->Montage_GetCurrentSection(ActiveReactionMontage) == Config->DownHoldSection)
	{
		ActiveSection = Config->DownHoldSection;
	}
	else
	{
		JumpReactionSection(Config->DownHoldSection);
	}
}

void UADEnemyHitReactionComponent::EnterAirLanding()
{
	Snapshot.ActiveStep = EADEnemyHitReactionStep::AirLanding;
	if (!JumpReactionSection(ResolveConfig()->LandingDownSection))
	{
		EnterAirGroundedWait();
	}
}

void UADEnemyHitReactionComponent::EnterAirGetUp()
{
	Snapshot.ActiveStep = EADEnemyHitReactionStep::AirGetUp;
	if (!JumpReactionSection(ResolveConfig()->AirGetUpSection))
	{
		CompleteReaction();
	}
}

void UADEnemyHitReactionComponent::CompleteReaction()
{
	StopReactionMontage(0.05f);
	Snapshot.ActiveMode = EADEnemyHitReactionMode::None;
	Snapshot.ActiveStep = EADEnemyHitReactionStep::None;
	Snapshot.ReactionSerial = 0;
	StepRemaining = 0.0f;
	bGroundHitWillKnockDown = false;
	bLoggedAnimationFailure = false;
	UpdateHitReactTag();
	UpdateTickEnabled();
}

bool UADEnemyHitReactionComponent::PlayReactionSection(
	UAnimMontage* Montage,
	const FName Section,
	const bool bRestartMontage)
{
	AADEnemyCharacter* Enemy = GetEnemyOwner();
	UAnimInstance* AnimInstance = Enemy != nullptr && Enemy->GetMesh() != nullptr
		? Enemy->GetMesh()->GetAnimInstance()
		: nullptr;
	const int32 SectionIndex = Montage != nullptr ? Montage->GetSectionIndex(Section) : INDEX_NONE;
	const USkeletalMesh* Mesh = Enemy != nullptr && Enemy->GetMesh() != nullptr
		? Enemy->GetMesh()->GetSkeletalMeshAsset()
		: nullptr;
	if (Montage == nullptr || AnimInstance == nullptr || Section.IsNone() || SectionIndex == INDEX_NONE
		|| Mesh == nullptr || Montage->GetSkeleton() == nullptr || Mesh->GetSkeleton() != Montage->GetSkeleton())
	{
		LogAnimationFailureOnce(TEXT("invalid Montage, Section, AnimInstance, or Skeleton"), Montage, Section);
		return false;
	}

	if (bRestartMontage)
	{
		StopReactionMontage(0.03f);
		if (AnimInstance->Montage_Play(Montage) <= 0.0f)
		{
			LogAnimationFailureOnce(TEXT("AnimInstance rejected Montage_Play"), Montage, Section);
			return false;
		}
		ActiveReactionMontage = Montage;
		ActiveMontageSerial = Snapshot.ReactionSerial;
		if (FAnimMontageInstance* Instance = AnimInstance->GetActiveInstanceForMontage(Montage))
		{
			ActiveMontageInstanceId = Instance->GetInstanceID();
		}
	}
	AnimInstance->Montage_JumpToSection(Section, Montage);
	AnimInstance->Montage_SetPosition(Montage, Montage->CompositeSections[SectionIndex].GetTime());
	ActiveSection = Section;
	if (!IsMontageSessionValid())
	{
		LogAnimationFailureOnce(TEXT("Montage Session was not created"), Montage, Section);
		return false;
	}
	return true;
}

bool UADEnemyHitReactionComponent::JumpReactionSection(const FName Section)
{
	if (!IsMontageSessionValid() || Section.IsNone()
		|| ActiveReactionMontage->GetSectionIndex(Section) == INDEX_NONE)
	{
		LogAnimationFailureOnce(TEXT("could not enter configured Montage Section"), ActiveReactionMontage, Section);
		return false;
	}
	AADEnemyCharacter* Enemy = GetEnemyOwner();
	UAnimInstance* AnimInstance = Enemy->GetMesh()->GetAnimInstance();
	const int32 SectionIndex = ActiveReactionMontage->GetSectionIndex(Section);
	AnimInstance->Montage_JumpToSection(Section, ActiveReactionMontage);
	AnimInstance->Montage_SetPosition(
		ActiveReactionMontage, ActiveReactionMontage->CompositeSections[SectionIndex].GetTime());
	ActiveSection = Section;
	return true;
}

bool UADEnemyHitReactionComponent::HasActiveSectionReachedEnd(const FName Section) const
{
	if (!IsMontageSessionValid() || ActiveSection != Section)
	{
		return false;
	}
	const int32 SectionIndex = ActiveReactionMontage->GetSectionIndex(Section);
	if (SectionIndex == INDEX_NONE)
	{
		return true;
	}
	float Start = 0.0f;
	float End = 0.0f;
	ActiveReactionMontage->GetSectionStartAndEndTime(SectionIndex, Start, End);
	const UAnimInstance* AnimInstance = GetEnemyOwner()->GetMesh()->GetAnimInstance();
	return AnimInstance->Montage_GetPosition(ActiveReactionMontage) >= End - (1.0f / 120.0f);
}

bool UADEnemyHitReactionComponent::IsMontageSessionValid() const
{
	const AADEnemyCharacter* Enemy = GetEnemyOwner();
	const UAnimInstance* AnimInstance = Enemy != nullptr && Enemy->GetMesh() != nullptr
		? Enemy->GetMesh()->GetAnimInstance()
		: nullptr;
	if (AnimInstance == nullptr || ActiveReactionMontage == nullptr
		|| ActiveMontageSerial != Snapshot.ReactionSerial)
	{
		return false;
	}
	const FAnimMontageInstance* Instance = AnimInstance->GetActiveInstanceForMontage(ActiveReactionMontage);
	return Instance != nullptr && Instance->GetInstanceID() == ActiveMontageInstanceId;
}

void UADEnemyHitReactionComponent::StopReactionMontage(const float BlendOutTime)
{
	if (AADEnemyCharacter* Enemy = GetEnemyOwner(); Enemy != nullptr && Enemy->GetMesh() != nullptr)
	{
		if (UAnimInstance* AnimInstance = Enemy->GetMesh()->GetAnimInstance();
			AnimInstance != nullptr && ActiveReactionMontage != nullptr)
		{
			AnimInstance->Montage_Stop(FMath::Max(0.0f, BlendOutTime), ActiveReactionMontage);
		}
	}
	ActiveReactionMontage = nullptr;
	ActiveMontageInstanceId = INDEX_NONE;
	ActiveMontageSerial = 0;
	ActiveSection = NAME_None;
}

void UADEnemyHitReactionComponent::LogAnimationFailureOnce(
	const TCHAR* Reason,
	UAnimMontage* Montage,
	const FName Section)
{
	if (bLoggedAnimationFailure)
	{
		return;
	}
	bLoggedAnimationFailure = true;
	UE_LOG(LogActionDemo, Error,
		TEXT("[ActionDemo] Enemy hit reaction animation degraded without blocking logic. Owner=%s Mode=%d Step=%d Serial=%d Montage=%s Section=%s Reason=%s"),
		*GetNameSafe(GetOwner()), static_cast<int32>(Snapshot.ActiveMode), static_cast<int32>(Snapshot.ActiveStep),
		Snapshot.ReactionSerial, *GetNameSafe(Montage), *Section.ToString(), Reason);
}

void UADEnemyHitReactionComponent::HandleOwnerLanded(const FHitResult& Hit)
{
	if (Snapshot.ActiveMode == EADEnemyHitReactionMode::Air
		&& Snapshot.ActiveStep == EADEnemyHitReactionStep::AirFalling)
	{
		EnterAirLanding();
		UpdateTickEnabled();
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

void UADEnemyHitReactionComponent::TickGroundCountWindow(const float DeltaTime)
{
	if (Snapshot.GroundHitCount <= 0)
	{
		return;
	}
	GroundCountRemaining = FMath::Max(0.0f, GroundCountRemaining - FMath::Max(0.0f, DeltaTime));
	if (GroundCountRemaining <= 0.0f)
	{
		Snapshot.GroundHitCount = 0;
	}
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
		if (!bReactionChangedDuringFreeze)
		{
			if (UAnimInstance* AnimInstance = Enemy->GetMesh() != nullptr ? Enemy->GetMesh()->GetAnimInstance() : nullptr;
			AnimInstance != nullptr && PausedMontage != nullptr && AnimInstance->Montage_IsActive(PausedMontage))
			{
				AnimInstance->Montage_Resume(PausedMontage);
			}
		}
		if (AADEnemyAIController* Controller = Cast<AADEnemyAIController>(Enemy->GetController()))
		{
			if (UStateTreeComponent* StateTree = Controller->GetCombatStateTreeComponent();
				StateTree != nullptr && bStateTreeTickWasEnabled)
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
		ResumeReactionChangedDuringFreeze();
	}
	PausedMontage = nullptr;
	bStateTreeTickWasEnabled = false;
	bPathFollowingPaused = false;
	bReactionChangedDuringFreeze = false;
	FrozenAirVelocity = FVector::ZeroVector;
	UpdateHitReactTag();
	UpdateTickEnabled();
}

void UADEnemyHitReactionComponent::ResetReactionState()
{
	EndActionFreeze(false);
	StopReactionMontage(0.0f);
	Snapshot = FADEnemyHitReactionSnapshot();
	StepRemaining = 0.0f;
	GroundCountRemaining = 0.0f;
	bGroundHitWillKnockDown = false;
	bLoggedAnimationFailure = false;
	bReactionChangedDuringFreeze = false;
	FrozenAirVelocity = FVector::ZeroVector;
	UpdateHitReactTag();
	SetComponentTickEnabled(false);
}

void UADEnemyHitReactionComponent::Configure(UADEnemyHitReactionConfigData* InConfig)
{
	ReactionConfig = InConfig;
}

const UADEnemyHitReactionConfigData* UADEnemyHitReactionComponent::ResolveConfig() const
{
	return ReactionConfig != nullptr ? ReactionConfig.Get() : GetDefault<UADEnemyHitReactionConfigData>();
}

AADEnemyCharacter* UADEnemyHitReactionComponent::GetEnemyOwner() const
{
	return Cast<AADEnemyCharacter>(GetOwner());
}

void UADEnemyHitReactionComponent::UpdateHitReactTag()
{
	AADEnemyCharacter* Enemy = GetEnemyOwner();
	UADAbilitySystemComponent* ASC = Enemy != nullptr ? Enemy->GetADAbilitySystemComponent() : nullptr;
	if (ASC == nullptr)
	{
		return;
	}
	const bool bShouldHaveTag = Snapshot.IsActive() || bActionFrozen;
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
	SetComponentTickEnabled(bActionFrozen || Snapshot.IsActive() || Snapshot.GroundHitCount > 0);
}

void UADEnemyHitReactionComponent::ResumeReactionChangedDuringFreeze()
{
	if (!bReactionChangedDuringFreeze || !Snapshot.IsActive())
	{
		return;
	}

	const UADEnemyHitReactionConfigData* Config = ResolveConfig();
	if (Snapshot.ActiveMode == EADEnemyHitReactionMode::Ground
		&& Snapshot.ActiveStep == EADEnemyHitReactionStep::GroundHit)
	{
		if (!PlayReactionSection(Config->GroundReactionMontage, Config->GroundHitSection, true))
		{
			bGroundHitWillKnockDown ? EnterGroundLanding() : CompleteReaction();
			return;
		}
		if (bGroundHitWillKnockDown)
		{
			if (AADEnemyCharacter* Enemy = GetEnemyOwner(); Enemy != nullptr && Enemy->GetMesh() != nullptr)
			{
				if (UAnimInstance* AnimInstance = Enemy->GetMesh()->GetAnimInstance())
				{
					AnimInstance->Montage_SetNextSection(
						Config->GroundHitSection, Config->LandingDownSection, Config->GroundReactionMontage);
				}
			}
		}
	}
	else if (Snapshot.ActiveMode == EADEnemyHitReactionMode::Air
		&& (Snapshot.ActiveStep == EADEnemyHitReactionStep::AirHit
			|| Snapshot.ActiveStep == EADEnemyHitReactionStep::AirFalling))
	{
		if (AADEnemyCharacter* Enemy = GetEnemyOwner())
		{
			if (UCharacterMovementComponent* Movement = Enemy->GetCharacterMovement())
			{
				if (Snapshot.ActiveStep == EADEnemyHitReactionStep::AirFalling)
				{
					Enemy->LaunchCharacter(FrozenAirVelocity, true, true);
				}
				else
				{
					Movement->SetMovementMode(MOVE_Flying);
					Movement->Velocity = FVector::ZeroVector;
				}
			}
		}
		PlayReactionSection(Config->AirReactionMontage, Config->AirHitSection, true);
	}
}
