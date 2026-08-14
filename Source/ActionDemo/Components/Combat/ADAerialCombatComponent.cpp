#include "Components/Combat/ADAerialCombatComponent.h"

#include "Character/Base/ADCharacterBase.h"
#include "Character/Data/ADAerialCombatConfigData.h"
#include "Components/CapsuleComponent.h"
#include "Core/ADLog.h"
#include "Engine/World.h"
#include "MotionWarpingComponent.h"

UADAerialCombatComponent::UADAerialCombatComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UADAerialCombatComponent::BeginPlay()
{
	Super::BeginPlay();
	CacheOwnerReferences();
	if (MovementComponent != nullptr)
	{
		// 根运动由 CharacterMovement 先结算，组件再依据实际位移只补足缺少的下降量。
		AddTickPrerequisiteComponent(MovementComponent);
	}
}

void UADAerialCombatComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearAerialWarpTarget();
	StateMachine.ResetToGrounded();
	Super::EndPlay(EndPlayReason);
}

void UADAerialCombatComponent::ConfigureAerialCombatConfig(UADAerialCombatConfigData* InConfig)
{
	AerialCombatConfig = InConfig;
}

bool UADAerialCombatComponent::CanBeginAerialAction(const FADAerialActionSettings& Settings) const
{
	return StateMachine.CanBeginAction(Settings)
		|| (Settings.Role == EADAerialActionRole::StartCombo
			&& StateMachine.GetSnapshot().Phase == EADAerialCombatPhase::Grounded
			&& Settings.ComboFamilyTag.IsValid());
}

int32 UADAerialCombatComponent::OpenAirborneOpportunity()
{
	CacheOwnerReferences();
	return StateMachine.OpenAirborneOpportunity();
}

bool UADAerialCombatComponent::BeginAerialAction(const FADAerialActionSettings& Settings, int32 ActionSerial)
{
	CacheOwnerReferences();
	if (MovementComponent == nullptr)
	{
		return false;
	}

	// 地面升空攻击本身也是明确入口：先创建离地周期，再原子消费这次机会。
	if (Settings.Role == EADAerialActionRole::StartCombo
		&& StateMachine.GetSnapshot().Phase == EADAerialCombatPhase::Grounded)
	{
		StateMachine.OpenAirborneOpportunity();
	}

	if (!StateMachine.BeginAction(Settings, ActionSerial))
	{
		return false;
	}

	bCurrentActionUsesImmediateLoopDescent = Settings.UsesImmediateLoopDescent();
	ResetDescentMovementTracking();
	SetAerialMovementMode();
	if (Settings.bNormalizeHeightOnStart)
	{
		TryUpdateAerialWarpTarget();
	}
	else
	{
		ClearAerialWarpTarget();
	}
	SetComponentTickEnabled(true);
	return true;
}

bool UADAerialCombatComponent::PrepareAerialHandoff(int32 OutgoingActionSerial, const FGameplayTag& IncomingFamilyTag)
{
	return StateMachine.PrepareHandoff(OutgoingActionSerial, IncomingFamilyTag);
}

bool UADAerialCombatComponent::BeginDescent(int32 AirborneCycleSerial, int32 ActionSerial)
{
	const bool bChanged = StateMachine.BeginDescent(AirborneCycleSerial, ActionSerial);
	if (bChanged)
	{
		if (OwnerCharacter != nullptr)
		{
			PreviousDescentLocationZ = OwnerCharacter->GetActorLocation().Z;
			bHasPreviousDescentLocation = true;
		}
		SetComponentTickEnabled(true);
	}
	return bChanged;
}

bool UADAerialCombatComponent::EndAerialAction(int32 ActionSerial)
{
	if (!StateMachine.EndAction(ActionSerial))
	{
		return false;
	}

	ClearAerialWarpTarget();
	ResetDescentMovementTracking();
	if (StateMachine.GetSnapshot().Phase == EADAerialCombatPhase::LockedUntilLanding)
	{
		RestoreFallingMovementMode();
		SetComponentTickEnabled(false);
	}
	return true;
}

bool UADAerialCombatComponent::AbortAerialHandoff(int32 OutgoingActionSerial)
{
	if (!StateMachine.AbortHandoff(OutgoingActionSerial))
	{
		return false;
	}
	ClearAerialWarpTarget();
	ResetDescentMovementTracking();
	RestoreFallingMovementMode();
	SetComponentTickEnabled(true);
	return true;
}

int32 UADAerialCombatComponent::ResetAerialComboUsage(FGameplayTag ReasonTag)
{
	UE_LOG(LogActionDemo, Verbose, TEXT("[ActionDemo] Reset aerial combo usage. Character=%s Reason=%s"),
		*GetNameSafe(OwnerCharacter), *ReasonTag.ToString());
	ClearAerialWarpTarget();
	ResetDescentMovementTracking();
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
			ClearAerialWarpTarget();
			ResetDescentMovementTracking();
			SetComponentTickEnabled(false);
			OnAerialLanded.Broadcast(PreviousSnapshot.AirborneCycleSerial, PreviousSnapshot.ActiveActionSerial);
		}
	}
}

void UADAerialCombatComponent::ResetAerialCombatState(bool bRestoreMovement)
{
	ClearAerialWarpTarget();
	StateMachine.ResetToGrounded();
	ResetDescentMovementTracking();
	SetComponentTickEnabled(false);
	if (bRestoreMovement)
	{
		RestoreFallingMovementMode();
	}
}

float UADAerialCombatComponent::GetLandingMontageBlendOutTime() const
{
	return GetResolvedConfig()->LandingMontageBlendOutTime;
}

float UADAerialCombatComponent::GetFixedJumpHeight() const
{
	return GetResolvedConfig()->FixedJumpHeight;
}

void UADAerialCombatComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (StateMachine.GetSnapshot().Phase != EADAerialCombatPhase::Descending)
	{
		return;
	}

	ApplyImmediateLoopDescentFallback(DeltaTime);
	if (!IsCloseEnoughToLand())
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

void UADAerialCombatComponent::ApplyImmediateLoopDescentFallback(float DeltaTime)
{
	if (!bCurrentActionUsesImmediateLoopDescent || OwnerCharacter == nullptr || MovementComponent == nullptr
		|| MovementComponent->UpdatedComponent == nullptr || MovementComponent->MovementMode != MOVE_Flying)
	{
		return;
	}

	const float CurrentLocationZ = OwnerCharacter->GetActorLocation().Z;
	if (!bHasPreviousDescentLocation)
	{
		PreviousDescentLocationZ = CurrentLocationZ;
		bHasPreviousDescentLocation = true;
		return;
	}

	const float SupplementalDistance = ADAerialCombat::CalculateSupplementalDescentDistance(
		PreviousDescentLocationZ, CurrentLocationZ, DeltaTime, GetResolvedConfig()->ImmediateLoopMinimumDescentSpeed);
	if (SupplementalDistance > KINDA_SMALL_NUMBER)
	{
		// Sweep 保留平台碰撞；水平和额外垂直根运动仍由 Montage 原样驱动。
		FHitResult Hit;
		MovementComponent->SafeMoveUpdatedComponent(
			-FVector::UpVector * SupplementalDistance,
			MovementComponent->UpdatedComponent->GetComponentQuat(), true, Hit);
	}

	PreviousDescentLocationZ = OwnerCharacter->GetActorLocation().Z;
}

void UADAerialCombatComponent::ResetDescentMovementTracking()
{
	bCurrentActionUsesImmediateLoopDescent = false;
	bHasPreviousDescentLocation = false;
	PreviousDescentLocationZ = 0.0f;
}

void UADAerialCombatComponent::CacheOwnerReferences()
{
	OwnerCharacter = Cast<AADCharacterBase>(GetOwner());
	MovementComponent = OwnerCharacter != nullptr ? OwnerCharacter->GetCharacterMovement() : nullptr;
	MotionWarpingComponent = OwnerCharacter != nullptr ? OwnerCharacter->GetMotionWarpingComponent() : nullptr;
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

bool UADAerialCombatComponent::TryUpdateAerialWarpTarget()
{
	const UADAerialCombatConfigData* Config = GetResolvedConfig();
	if (OwnerCharacter == nullptr || MotionWarpingComponent == nullptr || GetWorld() == nullptr)
	{
		ClearAerialWarpTarget();
		return false;
	}

	const FVector Start = OwnerCharacter->GetActorLocation();
	const FVector End = Start - FVector::UpVector * Config->FloorProbeDistance;
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ActionDemoAerialFloor), false, OwnerCharacter);
	FHitResult FloorHit;
	if (!GetWorld()->LineTraceSingleByChannel(FloorHit, Start, End, Config->FloorTraceChannel, QueryParams))
	{
		// 探测失败不拒绝出招，只移除校准目标并按当前高度消费原始根运动。
		ClearAerialWarpTarget();
		return false;
	}

	FVector TargetLocation = Start;
	TargetLocation.Z = FloorHit.ImpactPoint.Z + Config->TargetGroundClearance;
	if (const UCapsuleComponent* Capsule = OwnerCharacter->GetCapsuleComponent())
	{
		const FCollisionShape Shape = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight());
		if (GetWorld()->OverlapBlockingTestByChannel(TargetLocation, OwnerCharacter->GetActorQuat(),
			Capsule->GetCollisionObjectType(), Shape, QueryParams))
		{
			ClearAerialWarpTarget();
			return false;
		}
	}

	MotionWarpingComponent->AddOrUpdateWarpTargetFromTransform(
		ADAerialCombat::WarpTargetName, FTransform(OwnerCharacter->GetActorRotation(), TargetLocation));
	return true;
}

void UADAerialCombatComponent::ClearAerialWarpTarget() const
{
	if (MotionWarpingComponent != nullptr)
	{
		MotionWarpingComponent->RemoveWarpTarget(ADAerialCombat::WarpTargetName);
	}
}

bool UADAerialCombatComponent::IsCloseEnoughToLand() const
{
	const UADAerialCombatConfigData* Config = GetResolvedConfig();
	if (OwnerCharacter == nullptr || GetWorld() == nullptr)
	{
		return false;
	}
	const UCapsuleComponent* Capsule = OwnerCharacter->GetCapsuleComponent();
	const float HalfHeight = Capsule != nullptr ? Capsule->GetScaledCapsuleHalfHeight() : 0.0f;
	const FVector Start = OwnerCharacter->GetActorLocation();
	const FVector End = Start - FVector::UpVector * (HalfHeight + Config->LandingDetectionDistance);
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ActionDemoAerialLanding), false, OwnerCharacter);
	FHitResult FloorHit;
	return GetWorld()->LineTraceSingleByChannel(FloorHit, Start, End, Config->FloorTraceChannel, QueryParams);
}

const UADAerialCombatConfigData* UADAerialCombatComponent::GetResolvedConfig() const
{
	return AerialCombatConfig != nullptr ? AerialCombatConfig.Get() : GetDefault<UADAerialCombatConfigData>();
}
