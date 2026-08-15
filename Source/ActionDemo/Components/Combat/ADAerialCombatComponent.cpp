#include "Components/Combat/ADAerialCombatComponent.h"

#include "Character/Base/ADCharacterBase.h"
#include "Components/CapsuleComponent.h"
#include "Core/ADLog.h"
#include "Engine/World.h"

namespace
{
	constexpr float RootMotionLandingDetectionDistance = 12.0f;
}

UADAerialCombatComponent::UADAerialCombatComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UADAerialCombatComponent::BeginPlay()
{
	Super::BeginPlay();
	CacheOwnerReferences();
}

void UADAerialCombatComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StateMachine.ResetToGrounded();
	Super::EndPlay(EndPlayReason);
}

EADAerialResolvedEntry UADAerialCombatComponent::ResolveAerialEntry(
	EADAerialEntryPolicy EntryPolicy,
	const FGameplayTag& ComboFamilyTag) const
{
	return StateMachine.ResolveEntry(EntryPolicy, ComboFamilyTag);
}

int32 UADAerialCombatComponent::OpenAirborneOpportunity()
{
	CacheOwnerReferences();
	return StateMachine.OpenAirborneOpportunity();
}

bool UADAerialCombatComponent::BeginAerialAction(
	EADAerialResolvedEntry ResolvedEntry,
	const FGameplayTag& ComboFamilyTag,
	int32 ActionSerial)
{
	CacheOwnerReferences();
	if (MovementComponent == nullptr
		|| !StateMachine.BeginAction(ResolvedEntry, ComboFamilyTag, ActionSerial))
	{
		return false;
	}

	bUseRootMotionLandingDetection = false;
	SetAerialMovementMode();
	SetComponentTickEnabled(false);
	return true;
}

bool UADAerialCombatComponent::PrepareAerialHandoff(
	int32 OutgoingActionSerial,
	const FGameplayTag& IncomingFamilyTag)
{
	return StateMachine.PrepareHandoff(OutgoingActionSerial, IncomingFamilyTag);
}

bool UADAerialCombatComponent::BeginRootMotionDescent(int32 AirborneCycleSerial, int32 ActionSerial)
{
	if (!StateMachine.BeginDescent(AirborneCycleSerial, ActionSerial))
	{
		return false;
	}

	bUseRootMotionLandingDetection = true;
	SetComponentTickEnabled(true);
	return true;
}

bool UADAerialCombatComponent::BeginGravityDescent(int32 AirborneCycleSerial, int32 ActionSerial)
{
	const FADAerialCombatSnapshot Snapshot = StateMachine.GetSnapshot();
	const bool bCurrentWindup = Snapshot.Phase == EADAerialCombatPhase::Descending
		&& Snapshot.AirborneCycleSerial == AirborneCycleSerial
		&& Snapshot.ActiveActionSerial == ActionSerial;
	if (!bCurrentWindup && !StateMachine.BeginDescent(AirborneCycleSerial, ActionSerial))
	{
		return false;
	}

	// Falling 保留动画水平根运动，但 Z 轴由 CharacterMovement 的重力与地面碰撞权威驱动。
	bUseRootMotionLandingDetection = false;
	RestoreFallingMovementMode();
	SetComponentTickEnabled(false);
	return MovementComponent != nullptr && MovementComponent->MovementMode == MOVE_Falling;
}

bool UADAerialCombatComponent::BeginLandingAttackWindup(int32 AirborneCycleSerial, int32 ActionSerial)
{
	if (!StateMachine.BeginDescent(AirborneCycleSerial, ActionSerial))
	{
		return false;
	}

	// 起手阶段已锁定空连，但保持 Flying 以完整消费“先上升”的三轴根运动。
	bUseRootMotionLandingDetection = false;
	SetAerialMovementMode();
	SetComponentTickEnabled(false);
	return MovementComponent != nullptr && MovementComponent->MovementMode == MOVE_Flying;
}

bool UADAerialCombatComponent::EndAerialAction(int32 ActionSerial)
{
	if (!StateMachine.EndAction(ActionSerial))
	{
		return false;
	}

	bUseRootMotionLandingDetection = false;
	if (StateMachine.GetSnapshot().Phase == EADAerialCombatPhase::LockedUntilLanding)
	{
		RestoreFallingMovementMode();
	}
	SetComponentTickEnabled(false);
	return true;
}

bool UADAerialCombatComponent::AbortAerialHandoff(int32 OutgoingActionSerial)
{
	if (!StateMachine.AbortHandoff(OutgoingActionSerial))
	{
		return false;
	}

	bUseRootMotionLandingDetection = false;
	RestoreFallingMovementMode();
	SetComponentTickEnabled(false);
	return true;
}

int32 UADAerialCombatComponent::ResetAerialComboUsage(FGameplayTag ReasonTag)
{
	UE_LOG(LogActionDemo, Verbose, TEXT("[ActionDemo] Reset aerial combo usage. Character=%s Reason=%s"),
		*GetNameSafe(OwnerCharacter), *ReasonTag.ToString());
	bUseRootMotionLandingDetection = false;
	RestoreFallingMovementMode();
	SetComponentTickEnabled(false);
	return StateMachine.ResetComboUsage();
}

void UADAerialCombatComponent::HandleMovementModeChanged(EMovementMode PreviousMode, uint8 PreviousCustomMode)
{
	CacheOwnerReferences();
	if (MovementComponent == nullptr || bChangingMovementModeInternally)
	{
		return;
	}

	if (MovementComponent->MovementMode == MOVE_Walking || MovementComponent->MovementMode == MOVE_NavWalking)
	{
		const FADAerialCombatSnapshot PreviousSnapshot = StateMachine.GetSnapshot();
		if (PreviousSnapshot.Phase != EADAerialCombatPhase::Grounded)
		{
			StateMachine.Land();
			bUseRootMotionLandingDetection = false;
			SetComponentTickEnabled(false);
			OnAerialLanded.Broadcast(PreviousSnapshot.AirborneCycleSerial, PreviousSnapshot.ActiveActionSerial);
		}
	}
}

void UADAerialCombatComponent::ResetAerialCombatState(bool bRestoreMovement)
{
	StateMachine.ResetToGrounded();
	bUseRootMotionLandingDetection = false;
	SetComponentTickEnabled(false);
	if (bRestoreMovement)
	{
		RestoreFallingMovementMode();
	}
}

void UADAerialCombatComponent::TickComponent(
	float DeltaTime,
	ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!bUseRootMotionLandingDetection
		|| StateMachine.GetSnapshot().Phase != EADAerialCombatPhase::Descending
		|| !IsCloseEnoughToLand())
	{
		return;
	}

	if (MovementComponent != nullptr)
	{
		bChangingMovementModeInternally = true;
		MovementComponent->SetMovementMode(MOVE_Walking);
		bChangingMovementModeInternally = false;
		HandleMovementModeChanged(MOVE_Flying, 0);
	}
}

void UADAerialCombatComponent::CacheOwnerReferences()
{
	OwnerCharacter = Cast<AADCharacterBase>(GetOwner());
	MovementComponent = OwnerCharacter != nullptr ? OwnerCharacter->GetCharacterMovement() : nullptr;
}

void UADAerialCombatComponent::SetAerialMovementMode()
{
	if (MovementComponent == nullptr || MovementComponent->MovementMode == MOVE_Flying)
	{
		return;
	}
	bChangingMovementModeInternally = true;
	MovementComponent->SetMovementMode(MOVE_Flying);
	bChangingMovementModeInternally = false;
}

void UADAerialCombatComponent::RestoreFallingMovementMode()
{
	if (MovementComponent == nullptr || MovementComponent->MovementMode != MOVE_Flying)
	{
		return;
	}
	bChangingMovementModeInternally = true;
	MovementComponent->SetMovementMode(MOVE_Falling);
	bChangingMovementModeInternally = false;
}

bool UADAerialCombatComponent::IsCloseEnoughToLand() const
{
	if (OwnerCharacter == nullptr || GetWorld() == nullptr)
	{
		return false;
	}
	const UCapsuleComponent* Capsule = OwnerCharacter->GetCapsuleComponent();
	const float HalfHeight = Capsule != nullptr ? Capsule->GetScaledCapsuleHalfHeight() : 0.0f;
	const FVector Start = OwnerCharacter->GetActorLocation();
	const FVector End = Start - FVector::UpVector * (HalfHeight + RootMotionLandingDetectionDistance);
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ActionDemoAerialLanding), false, OwnerCharacter);
	FHitResult FloorHit;
	return GetWorld()->LineTraceSingleByChannel(FloorHit, Start, End, ECC_Visibility, QueryParams);
}
