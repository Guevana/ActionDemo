#include "AbilitySystem/Abilities/ADGameplayAbility_Dodge.h"
#include "Character/Base/ADCharacterBase.h"
#include "Components/Combat/ADDefenseComponent.h"

#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/ADLog.h"
#include "Core/Tags/ADGameplayTags.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "Math/RotationMatrix.h"

UADGameplayAbility_Dodge::UADGameplayAbility_Dodge()
{
	InputTag = ADGameplayTags::Input_Dodge;
	AbilityTag = ADGameplayTags::Ability_Dodge;
	bRequiresActionCancelRule = true;
	ActivationBlockedTags.AddTag(ADGameplayTags::State_Dead);
	ActivationBlockedTags.AddTag(ADGameplayTags::State_Hit_React);
}

void UADGameplayAbility_Dodge::ActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	// InstancedPerActor 会复用同一对象；先终止上一周期残留任务，避免迟到回调污染本次标签和 Montage。
	UnbindMovementUpdates();
	CleanupTasks();
	RemoveInvincibleTag();
	RemovePerfectDodgeTag();
	ResetActivationState();

	APawn* AvatarPawn = ActorInfo != nullptr ? Cast<APawn>(ActorInfo->AvatarActor.Get()) : nullptr;
	if (AvatarPawn == nullptr)
	{
		UE_LOG(LogActionDemo, Error, TEXT("[ActionDemo] Dodge ability %s requires a Pawn avatar."), *GetNameSafe(GetClass()));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	CaptureDodgeInputDirection(ActorInfo);
	// 普通闪避保持独立可用。缺少对应完美动画的角色不登记成功奖励。
	const auto NormalType = ResolveDodgeMontageType(bHasDodgeInputDirection, false);
	if (!ResolveConfiguredMontage(NormalType) || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	if (!IsActive() || bIsAbilityEnding) return;

	auto* Character = Cast<AADCharacterBase>(AvatarPawn);
	auto* Defense = Character ? Character->GetDefenseComponent() : nullptr;
	const auto PerfectType = ResolveDodgeMontageType(bHasDodgeInputDirection, true);
	FADDefenseResult Prediction;
	if (Defense && ResolveConfiguredMontage(PerfectType))
	{
		Prediction = Defense->QueryIncomingHits(PerfectDodgePredictionHorizon);
	}
	ActiveDodgeMontageType = Prediction.bSucceeded ? PerfectType : NormalType;
	ActiveDodgeMontage = ResolveConfiguredMontage(ActiveDodgeMontageType);

	if (bHasDodgeInputDirection)
	{
		// 只使用水平 Yaw 对齐移动输入；无输入的后撤闪避保持原朝向。
		AvatarPawn->SetActorRotation(FRotationMatrix::MakeFromX(DodgeInputWorldDirection).Rotator());
	}

	DodgeMontageTask = CreateDodgeMontageTask(ActiveDodgeMontage);
	if (DodgeMontageTask == nullptr)
	{
		UE_LOG(
			LogActionDemo,
			Error,
			TEXT("[ActionDemo] Dodge ability %s failed to create Montage task for %s."),
			*GetNameSafe(GetClass()),
			*GetNameSafe(ActiveDodgeMontage));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	StartDodgeFinishedEventTask();
	if (!DodgeFinishedEventTask)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	auto* Task = DodgeMontageTask.Get();
	BeginDodgeWindows(ActorInfo);
	if (DodgeMontageTask != Task || !IsActive() || bIsAbilityEnding) return;
	BindMovementUpdates();

	// 播放失败会同步调用 EndAbility，标签委托也可能取消或重启闪避。
	Task->ReadyForActivation();
	if (DodgeMontageTask != Task || !IsActive() || bIsAbilityEnding) return;
	if (Prediction.bSucceeded && IsValid(Defense))
	{
		const auto* Anim = ActorInfo->GetAnimInstance();
		auto* ASC = ActorInfo->AbilitySystemComponent.Get();
		if (ASC && ASC->GetAnimatingAbility() == this && Anim && Anim->Montage_IsPlaying(ActiveDodgeMontage))
		{
			Prediction = Defense->CommitPerfectDodge(Prediction, PerfectDodgeTimeScale, PerfectDodgeSlowDuration);
			if (Prediction.bSucceeded && DodgeMontageTask == Task && IsActive() && !bIsAbilityEnding)
			{
				bPerfectDodgeTriggered = true;
				bPerfectDodgeTagAdded = true;
				ASC->AddLooseGameplayTag(ADGameplayTags::State_Dodge_Perfect);
				if (DodgeMontageTask == Task && bPerfectDodgeTagAdded) K2_OnPerfectDodgeTriggered(Prediction);
			}
		}
	}
	if (DodgeMontageTask == Task && IsActive() && !bIsAbilityEnding) K2_OnAbilityActivated();
}

void UADGameplayAbility_Dodge::EndAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility,
	bool bWasCancelled)
{
	if (bWasCancelled)
	{
		bIgnoreMontageAbort = true;
		StopActiveDodgeMontage(CancelMontageBlendOutTime);
	}

	UnbindMovementUpdates();
	RemoveInvincibleTag();
	RemovePerfectDodgeTag();
	CleanupTasks();

	K2_OnDodgeFinished(bWasCancelled);
	K2_OnAbilityEnded(bWasCancelled);

	ActiveDodgeMontage = nullptr;
	bDodgeFinishedReceived = false;
	bPerfectDodgeTriggered = false;
	bIgnoreMontageAbort = false;

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

EADDodgeMontageType UADGameplayAbility_Dodge::ResolveDodgeMontageType(bool bHasMovementInput, bool bPerfectDodge)
{
	if (bPerfectDodge)
	{
		return bHasMovementInput ? EADDodgeMontageType::PerfectForward : EADDodgeMontageType::PerfectBackward;
	}

	return bHasMovementInput ? EADDodgeMontageType::NormalForward : EADDodgeMontageType::NormalBackward;
}

FVector UADGameplayAbility_Dodge::ResolveDodgeInputDirection(
	const FVector& PendingMovementInput,
	const FVector& LastMovementInput)
{
	FVector InputDirection = PendingMovementInput;
	InputDirection.Z = 0.0f;
	if (InputDirection.Normalize())
	{
		return InputDirection;
	}

	InputDirection = LastMovementInput;
	InputDirection.Z = 0.0f;
	return InputDirection.GetSafeNormal();
}

void UADGameplayAbility_Dodge::ResetActivationState()
{
	bHasDodgeInputDirection = false;
	DodgeInputWorldDirection = FVector::ZeroVector;
	DodgeInputLocalDirection = FVector::ZeroVector;
	DodgeBlendSpaceInput = FVector2D::ZeroVector;
	ActiveDodgeMontageType = EADDodgeMontageType::NormalBackward;
	ActiveDodgeMontage = nullptr;
	bPerfectDodgeTriggered = false;
	bDodgeFinishedReceived = false;
	bIgnoreMontageAbort = false;
}

void UADGameplayAbility_Dodge::CleanupTasks()
{
	auto EndAndResetTask = [](auto& Task)
	{
		if (Task != nullptr)
		{
			Task->EndTask();
			Task = nullptr;
		}
	};

	EndAndResetTask(DodgeMontageTask);
	EndAndResetTask(DodgeFinishedEventTask);
	EndAndResetTask(InvincibleDelayTask);
}

void UADGameplayAbility_Dodge::BindMovementUpdates()
{
	BoundMovementCharacter = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	if (BoundMovementCharacter != nullptr)
	{
		BoundMovementCharacter->OnCharacterMovementUpdated.AddDynamic(this, &UADGameplayAbility_Dodge::HandleMovementUpdated);
	}
}

void UADGameplayAbility_Dodge::UnbindMovementUpdates()
{
	if (BoundMovementCharacter != nullptr)
	{
		BoundMovementCharacter->OnCharacterMovementUpdated.RemoveDynamic(this, &UADGameplayAbility_Dodge::HandleMovementUpdated);
		BoundMovementCharacter = nullptr;
	}
}

void UADGameplayAbility_Dodge::CaptureDodgeInputDirection(const FGameplayAbilityActorInfo* ActorInfo)
{
	APawn* AvatarPawn = ActorInfo != nullptr ? Cast<APawn>(ActorInfo->AvatarActor.Get()) : nullptr;
	if (AvatarPawn == nullptr)
	{
		return;
	}

	const FVector InputDirection = ResolveDodgeInputDirection(
		AvatarPawn->GetPendingMovementInputVector(),
		AvatarPawn->GetLastMovementInputVector());
	if (InputDirection.IsNearlyZero())
	{
		return;
	}

	DodgeInputWorldDirection = InputDirection;
	DodgeInputLocalDirection = AvatarPawn->GetActorTransform().InverseTransformVectorNoScale(InputDirection);
	DodgeInputLocalDirection.Z = 0.0f;
	DodgeInputLocalDirection.Normalize();
	DodgeBlendSpaceInput = FVector2D(DodgeInputLocalDirection.Y, DodgeInputLocalDirection.X);
	bHasDodgeInputDirection = true;
}

bool UADGameplayAbility_Dodge::HasCurrentMovementInput() const
{
	const APawn* AvatarPawn = Cast<APawn>(GetAvatarActorFromActorInfo());
	if (AvatarPawn == nullptr)
	{
		return false;
	}

	if (!ResolveDodgeInputDirection(
		AvatarPawn->GetPendingMovementInputVector(),
		AvatarPawn->GetLastMovementInputVector()).IsNearlyZero())
	{
		return true;
	}

	if (const ACharacter* Character = Cast<ACharacter>(AvatarPawn))
	{
		if (const UCharacterMovementComponent* MovementComponent = Character->GetCharacterMovement())
		{
			FVector CurrentAcceleration = MovementComponent->GetCurrentAcceleration();
			CurrentAcceleration.Z = 0.0f;
			return !CurrentAcceleration.IsNearlyZero();
		}
	}

	return false;
}

UAnimMontage* UADGameplayAbility_Dodge::ResolveConfiguredMontage(EADDodgeMontageType MontageType) const
{
	switch (MontageType)
	{
	case EADDodgeMontageType::NormalForward:
		return NormalForwardDodgeMontage;
	case EADDodgeMontageType::NormalBackward:
		return NormalBackwardDodgeMontage;
	case EADDodgeMontageType::PerfectForward:
		return PerfectForwardDodgeMontage;
	case EADDodgeMontageType::PerfectBackward:
		return PerfectBackwardDodgeMontage;
	default:
		return nullptr;
	}
}

UAbilityTask_PlayMontageAndWait* UADGameplayAbility_Dodge::CreateDodgeMontageTask(UAnimMontage* Montage)
{
	if (Montage == nullptr)
	{
		return nullptr;
	}

	UAbilityTask_PlayMontageAndWait* NewTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
		this,
		TEXT("DodgeMontage"),
		Montage,
		DodgeMontageRate,
		NAME_None,
		false);
	if (NewTask == nullptr)
	{
		return nullptr;
	}

	NewTask->OnCompleted.AddDynamic(this, &UADGameplayAbility_Dodge::HandleDodgeMontageCompleted);
	NewTask->OnInterrupted.AddDynamic(this, &UADGameplayAbility_Dodge::HandleDodgeMontageAborted);
	NewTask->OnCancelled.AddDynamic(this, &UADGameplayAbility_Dodge::HandleDodgeMontageAborted);
	return NewTask;
}

void UADGameplayAbility_Dodge::StartDodgeFinishedEventTask()
{
	DodgeFinishedEventTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(
		this,
		ADGameplayTags::Event_Dodge_Finished,
		nullptr,
		false,
		true);
	if (DodgeFinishedEventTask != nullptr)
	{
		DodgeFinishedEventTask->EventReceived.AddDynamic(this, &UADGameplayAbility_Dodge::HandleDodgeFinishedEvent);
		DodgeFinishedEventTask->ReadyForActivation();
	}
}

void UADGameplayAbility_Dodge::BeginDodgeWindows(const FGameplayAbilityActorInfo* ActorInfo)
{
	if (ActorInfo == nullptr || ActorInfo->AbilitySystemComponent == nullptr)
	{
		return;
	}

	if (InvincibleDuration > 0.0f)
	{
		InvincibleDelayTask = UAbilityTask_WaitDelay::WaitDelay(this, InvincibleDuration);
		if (InvincibleDelayTask != nullptr)
		{
			InvincibleDelayTask->OnFinish.AddDynamic(this, &UADGameplayAbility_Dodge::HandleInvincibleWindowFinished);
			InvincibleDelayTask->ReadyForActivation();
			bInvincibleTagAdded = true;
			ActorInfo->AbilitySystemComponent->AddLooseGameplayTag(ADGameplayTags::Status_Invincible);
		}
	}
}

void UADGameplayAbility_Dodge::RemoveDodgeWindowTag(const FGameplayTag& WindowTag, bool& bTagAddedFlag)
{
	if (!bTagAddedFlag)
	{
		return;
	}

	bTagAddedFlag = false;
	if (const auto* ActorInfo = GetCurrentActorInfo(); ActorInfo && ActorInfo->AbilitySystemComponent.IsValid())
	{
		ActorInfo->AbilitySystemComponent->RemoveLooseGameplayTag(WindowTag);
	}
}

void UADGameplayAbility_Dodge::RemoveInvincibleTag()
{
	RemoveDodgeWindowTag(ADGameplayTags::Status_Invincible, bInvincibleTagAdded);
}

void UADGameplayAbility_Dodge::RemovePerfectDodgeTag()
{
	RemoveDodgeWindowTag(ADGameplayTags::State_Dodge_Perfect, bPerfectDodgeTagAdded);
}

void UADGameplayAbility_Dodge::StopActiveDodgeMontage(float BlendOutTime) const
{
	const ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	if (Character == nullptr || Character->GetMesh() == nullptr || ActiveDodgeMontage == nullptr)
	{
		return;
	}

	if (UAnimInstance* AnimInstance = Character->GetMesh()->GetAnimInstance())
	{
		if (AnimInstance->Montage_IsActive(ActiveDodgeMontage))
		{
			AnimInstance->Montage_Stop(FMath::Max(0.0f, BlendOutTime), ActiveDodgeMontage);
		}
	}
}

void UADGameplayAbility_Dodge::FinishForMovementInput()
{
	if (bIsAbilityEnding)
	{
		return;
	}

	bIgnoreMontageAbort = true;
	StopActiveDodgeMontage(MovementExitMontageBlendOutTime);
	EndAbility(CurrentSpecHandle, GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
}

void UADGameplayAbility_Dodge::HandleDodgeFinishedEvent(FGameplayEventData Payload)
{
	if (bIsAbilityEnding || bDodgeFinishedReceived || ActiveDodgeMontage == nullptr)
	{
		return;
	}

	const UObject* EventSourceObject = Payload.OptionalObject.Get();
	if (EventSourceObject != ActiveDodgeMontage)
	{
		UE_LOG(
			LogActionDemo,
			Verbose,
			TEXT("[ActionDemo] Ignore dodge finished notify from mismatched animation. Ability=%s ExpectedMontage=%s EventSource=%s"),
			*GetNameSafe(GetClass()),
			*GetNameSafe(ActiveDodgeMontage),
			*GetNameSafe(EventSourceObject));
		return;
	}

	bDodgeFinishedReceived = true;
	if (HasCurrentMovementInput())
	{
		FinishForMovementInput();
	}
}

void UADGameplayAbility_Dodge::HandleInvincibleWindowFinished()
{
	if (!bIsAbilityEnding)
	{
		RemoveInvincibleTag();
	}
}

void UADGameplayAbility_Dodge::HandleDodgeMontageCompleted()
{
	if (bIsAbilityEnding)
	{
		return;
	}

	if (!bDodgeFinishedReceived)
	{
		UE_LOG(
			LogActionDemo,
			Error,
			TEXT("[ActionDemo] Dodge montage completed without AD Dodge Finished notify. Ability=%s Montage=%s. Ability will remain active until cancelled."),
			*GetNameSafe(GetClass()),
			*GetNameSafe(ActiveDodgeMontage));
		return;
	}

	EndAbility(CurrentSpecHandle, GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
}

void UADGameplayAbility_Dodge::HandleDodgeMontageAborted()
{
	if (bIsAbilityEnding || bIgnoreMontageAbort)
	{
		return;
	}

	EndAbility(CurrentSpecHandle, GetCurrentActorInfo(), GetCurrentActivationInfo(), true, true);
}

void UADGameplayAbility_Dodge::HandleMovementUpdated(float DeltaSeconds, FVector OldLocation, FVector OldVelocity)
{
	if (!bIsAbilityEnding && bDodgeFinishedReceived && HasCurrentMovementInput())
	{
		FinishForMovementInput();
	}
}
