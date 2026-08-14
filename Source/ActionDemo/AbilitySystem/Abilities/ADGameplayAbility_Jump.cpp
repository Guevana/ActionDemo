#include "AbilitySystem/Abilities/ADGameplayAbility_Jump.h"

#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Character/Base/ADCharacterBase.h"
#include "Components/Combat/ADAerialCombatComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/ADLog.h"
#include "Core/Tags/ADGameplayTags.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

UADGameplayAbility_Jump::UADGameplayAbility_Jump()
{
	InputTag = ADGameplayTags::Input_Jump;
	AbilityTag = ADGameplayTags::Ability_Jump;
	bRequiresActionCancelRule = false;
	ActivationRequiredTags.AddTag(ADGameplayTags::State_OnGround);
	ActivationBlockedTags.AddTag(ADGameplayTags::State_Dead);
	ActivationBlockedTags.AddTag(ADGameplayTags::State_Hit_React);
}

bool UADGameplayAbility_Jump::CanActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags,
	const FGameplayTagContainer* TargetTags,
	FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}

	const AADCharacterBase* Character = ActorInfo != nullptr ? Cast<AADCharacterBase>(ActorInfo->AvatarActor.Get()) : nullptr;
	const UADAerialCombatComponent* AerialComponent = Character != nullptr ? Character->GetAerialCombatComponent() : nullptr;
	const UCharacterMovementComponent* MovementComponent = Character != nullptr ? Character->GetCharacterMovement() : nullptr;
	return Character != nullptr && Character->CanJump()
		&& AerialComponent != nullptr
		&& AerialComponent->GetSnapshot().Phase == EADAerialCombatPhase::Grounded
		&& AerialComponent->GetFixedJumpHeight() > 0.0f
		&& MovementComponent != nullptr && FMath::Abs(MovementComponent->GetGravityZ()) > UE_KINDA_SMALL_NUMBER;
}

void UADGameplayAbility_Jump::ActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	CleanupMontageTask();
	ResetActivationState();

	AADCharacterBase* Character = ActorInfo != nullptr ? Cast<AADCharacterBase>(ActorInfo->AvatarActor.Get()) : nullptr;
	if (Character == nullptr || Character->GetAerialCombatComponent() == nullptr
		|| !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	UADAerialCombatComponent* AerialComponent = Character->GetAerialCombatComponent();
	const UCharacterMovementComponent* MovementComponent = Character->GetCharacterMovement();
	const float GravityMagnitude = MovementComponent != nullptr ? FMath::Abs(MovementComponent->GetGravityZ()) : 0.0f;
	const float JumpHeight = AerialComponent->GetFixedJumpHeight();
	if (GravityMagnitude <= UE_KINDA_SMALL_NUMBER || JumpHeight <= 0.0f)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	JumpInputWorldDirection = ResolveJumpInputDirection(
		Character->GetPendingMovementInputVector(),
		Character->GetLastMovementInputVector(),
		MovementComponent != nullptr ? MovementComponent->GetCurrentAcceleration() : FVector::ZeroVector,
		MovementInputThreshold);
	ActiveJumpMontageType = ResolveJumpMontageType(!JumpInputWorldDirection.IsNearlyZero());
	ActiveJumpMontage = ResolveConfiguredMontage(ActiveJumpMontageType);
	if (ActiveJumpMontage == nullptr)
	{
		UE_LOG(LogActionDemo, Error, TEXT("[ActionDemo] Jump ability %s has no Montage configured for type %d."),
			*GetNameSafe(GetClass()), static_cast<int32>(ActiveJumpMontageType));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	if (AerialComponent->OpenAirborneOpportunity() == INDEX_NONE)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// 点按跳跃不读取按住时长；按角色当前重力从固定高度反推竖直初速度，并保留水平速度。
	const float JumpVelocity = FMath::Sqrt(2.0f * GravityMagnitude * JumpHeight);
	Character->LaunchCharacter(FVector(0.0f, 0.0f, JumpVelocity), false, true);
	if (!CreateJumpMontageTask(ActiveJumpMontage))
	{
		UE_LOG(LogActionDemo, Error, TEXT("[ActionDemo] Jump ability %s failed to create Montage task for %s."),
			*GetNameSafe(GetClass()), *GetNameSafe(ActiveJumpMontage));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	JumpMontageTask->ReadyForActivation();
	K2_OnAbilityActivated();
}

void UADGameplayAbility_Jump::EndAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility,
	bool bWasCancelled)
{
	if (bWasCancelled)
	{
		bIgnoreMontageAbort = true;
		StopActiveJumpMontage(CancelMontageBlendOutTime);
	}

	CleanupMontageTask();
	K2_OnAbilityEnded(bWasCancelled);
	ResetActivationState();
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

EADJumpMontageType UADGameplayAbility_Jump::ResolveJumpMontageType(bool bHasMovementInput)
{
	return bHasMovementInput ? EADJumpMontageType::Forward : EADJumpMontageType::Standing;
}

FVector UADGameplayAbility_Jump::ResolveJumpInputDirection(
	const FVector& PendingMovementInput,
	const FVector& LastMovementInput,
	const FVector& CurrentAcceleration,
	float MinimumInputMagnitude)
{
	const float MinimumMagnitudeSquared = FMath::Square(FMath::Max(0.0f, MinimumInputMagnitude));
	const FVector Candidates[] = {PendingMovementInput, LastMovementInput, CurrentAcceleration};
	for (FVector Candidate : Candidates)
	{
		Candidate.Z = 0.0f;
		if (Candidate.SizeSquared() > MinimumMagnitudeSquared)
		{
			return Candidate.GetSafeNormal();
		}
	}
	return FVector::ZeroVector;
}

void UADGameplayAbility_Jump::ResetActivationState()
{
	ActiveJumpMontageType = EADJumpMontageType::Standing;
	JumpInputWorldDirection = FVector::ZeroVector;
	ActiveJumpMontage = nullptr;
	bIgnoreMontageAbort = false;
}

void UADGameplayAbility_Jump::CleanupMontageTask()
{
	if (JumpMontageTask != nullptr)
	{
		JumpMontageTask->EndTask();
		JumpMontageTask = nullptr;
	}
}

UAnimMontage* UADGameplayAbility_Jump::ResolveConfiguredMontage(EADJumpMontageType MontageType) const
{
	return MontageType == EADJumpMontageType::Forward ? ForwardJumpMontage.Get() : StandingJumpMontage.Get();
}

bool UADGameplayAbility_Jump::CreateJumpMontageTask(UAnimMontage* Montage)
{
	if (Montage == nullptr)
	{
		return false;
	}

	JumpMontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
		this, TEXT("JumpMontage"), Montage, JumpMontageRate, NAME_None, true);
	if (JumpMontageTask == nullptr)
	{
		return false;
	}

	JumpMontageTask->OnCompleted.AddDynamic(this, &UADGameplayAbility_Jump::HandleJumpMontageCompleted);
	JumpMontageTask->OnInterrupted.AddDynamic(this, &UADGameplayAbility_Jump::HandleJumpMontageAborted);
	JumpMontageTask->OnCancelled.AddDynamic(this, &UADGameplayAbility_Jump::HandleJumpMontageAborted);
	return true;
}

void UADGameplayAbility_Jump::StopActiveJumpMontage(float BlendOutTime) const
{
	const ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	if (Character == nullptr || Character->GetMesh() == nullptr || ActiveJumpMontage == nullptr)
	{
		return;
	}

	if (UAnimInstance* AnimInstance = Character->GetMesh()->GetAnimInstance())
	{
		AnimInstance->Montage_Stop(BlendOutTime, ActiveJumpMontage);
	}
}

void UADGameplayAbility_Jump::HandleJumpMontageCompleted()
{
	if (bIsAbilityEnding || JumpMontageTask == nullptr || ActiveJumpMontage == nullptr)
	{
		return;
	}
	EndAbility(CurrentSpecHandle, GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
}

void UADGameplayAbility_Jump::HandleJumpMontageAborted()
{
	if (bIsAbilityEnding || bIgnoreMontageAbort || JumpMontageTask == nullptr || ActiveJumpMontage == nullptr)
	{
		return;
	}
	EndAbility(CurrentSpecHandle, GetCurrentActorInfo(), GetCurrentActivationInfo(), true, true);
}
