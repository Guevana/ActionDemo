#include "AbilitySystem/Abilities/ADGameplayAbility_Dodge.h"

#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "AbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "Core/Tags/ADGameplayTags.h"
#include "GameFramework/Pawn.h"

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

	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	CaptureDodgeInputDirection(ActorInfo);

	// 终止上一激活周期可能残留的窗口/事件/Montage 任务，
	// 避免迟到回调摘掉本次激活刚加上的无敌与极限闪避标签。
	if (InvincibleDelayTask != nullptr)
	{
		InvincibleDelayTask->EndTask();
		InvincibleDelayTask = nullptr;
	}
	if (PerfectDodgeDelayTask != nullptr)
	{
		PerfectDodgeDelayTask->EndTask();
		PerfectDodgeDelayTask = nullptr;
	}
	if (PerfectDodgeEventTask != nullptr)
	{
		PerfectDodgeEventTask->EndTask();
		PerfectDodgeEventTask = nullptr;
	}
	if (DodgeMontageTask != nullptr)
	{
		DodgeMontageTask->EndTask();
		DodgeMontageTask = nullptr;
	}

	bPerfectDodgeTriggered = false;
	BeginDodgeWindows(ActorInfo);

	PerfectDodgeEventTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(
		this,
		ADGameplayTags::Event_Defense_PerfectDodge,
		nullptr,
		false,
		false);
	if (PerfectDodgeEventTask != nullptr)
	{
		PerfectDodgeEventTask->EventReceived.AddDynamic(this, &UADGameplayAbility_Dodge::HandlePerfectDodgeEvent);
		PerfectDodgeEventTask->ReadyForActivation();
	}

	K2_OnAbilityActivated();
	ActiveDodge(
		bHasDodgeInputDirection,
		DodgeInputWorldDirection,
		DodgeInputLocalDirection,
		DodgeBlendSpaceInput);

	TryFinishDodge();
}

void UADGameplayAbility_Dodge::EndAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility,
	bool bWasCancelled)
{
	RemoveInvincibleTag();
	RemovePerfectDodgeTag();

	InvincibleDelayTask = nullptr;
	PerfectDodgeDelayTask = nullptr;
	PerfectDodgeEventTask = nullptr;
	DodgeMontageTask = nullptr;

	K2_OnDodgeFinished(bWasCancelled);
	K2_OnAbilityEnded(bWasCancelled);

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UADGameplayAbility_Dodge::CaptureDodgeInputDirection(const FGameplayAbilityActorInfo* ActorInfo)
{
	bHasDodgeInputDirection = false;
	DodgeInputWorldDirection = FVector::ZeroVector;
	DodgeInputLocalDirection = FVector::ZeroVector;
	DodgeBlendSpaceInput = FVector2D::ZeroVector;

	if (ActorInfo == nullptr)
	{
		return;
	}

	APawn* AvatarPawn = Cast<APawn>(ActorInfo->AvatarActor.Get());
	if (AvatarPawn == nullptr)
	{
		return;
	}

	FVector CurrentInputDirection = AvatarPawn->GetPendingMovementInputVector();
	CurrentInputDirection.Z = 0.0f;
	if (!CurrentInputDirection.Normalize())
	{
		return;
	}

	DodgeInputWorldDirection = CurrentInputDirection;
	DodgeInputLocalDirection = AvatarPawn->GetActorTransform().InverseTransformVectorNoScale(DodgeInputWorldDirection);
	DodgeInputLocalDirection.Z = 0.0f;
	DodgeInputLocalDirection.Normalize();
	DodgeBlendSpaceInput = FVector2D(DodgeInputLocalDirection.Y, DodgeInputLocalDirection.X);
	bHasDodgeInputDirection = true;
}

void UADGameplayAbility_Dodge::BeginDodgeWindows(const FGameplayAbilityActorInfo* ActorInfo)
{
	if (ActorInfo == nullptr || ActorInfo->AbilitySystemComponent == nullptr)
	{
		return;
	}

	if (InvincibleDuration > 0.0f)
	{
		ActorInfo->AbilitySystemComponent->AddLooseGameplayTag(ADGameplayTags::Status_Invincible);
		bInvincibleTagAdded = true;

		InvincibleDelayTask = UAbilityTask_WaitDelay::WaitDelay(this, InvincibleDuration);
		if (InvincibleDelayTask != nullptr)
		{
			InvincibleDelayTask->OnFinish.AddDynamic(this, &UADGameplayAbility_Dodge::HandleInvincibleWindowFinished);
			InvincibleDelayTask->ReadyForActivation();
		}
	}

	if (PerfectDodgeDuration > 0.0f)
	{
		ActorInfo->AbilitySystemComponent->AddLooseGameplayTag(ADGameplayTags::State_Dodge_Perfect);
		bPerfectDodgeTagAdded = true;

		PerfectDodgeDelayTask = UAbilityTask_WaitDelay::WaitDelay(this, PerfectDodgeDuration);
		if (PerfectDodgeDelayTask != nullptr)
		{
			PerfectDodgeDelayTask->OnFinish.AddDynamic(this, &UADGameplayAbility_Dodge::HandlePerfectDodgeWindowFinished);
			PerfectDodgeDelayTask->ReadyForActivation();
		}
	}
}

void UADGameplayAbility_Dodge::RemoveInvincibleTag()
{
	if (!bInvincibleTagAdded)
	{
		return;
	}

	if (const FGameplayAbilityActorInfo* ActorInfo = GetCurrentActorInfo())
	{
		if (ActorInfo->AbilitySystemComponent != nullptr)
		{
			ActorInfo->AbilitySystemComponent->RemoveLooseGameplayTag(ADGameplayTags::Status_Invincible);
		}
	}

	bInvincibleTagAdded = false;
}

void UADGameplayAbility_Dodge::RemovePerfectDodgeTag()
{
	if (!bPerfectDodgeTagAdded)
	{
		return;
	}

	if (const FGameplayAbilityActorInfo* ActorInfo = GetCurrentActorInfo())
	{
		if (ActorInfo->AbilitySystemComponent != nullptr)
		{
			ActorInfo->AbilitySystemComponent->RemoveLooseGameplayTag(ADGameplayTags::State_Dodge_Perfect);
		}
	}

	bPerfectDodgeTagAdded = false;
}

void UADGameplayAbility_Dodge::TryFinishDodge()
{
	if (!bIsAbilityEnding && !bInvincibleTagAdded && !bPerfectDodgeTagAdded)
	{
		EndAbility(CurrentSpecHandle, GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
	}
}

void UADGameplayAbility_Dodge::HandleInvincibleWindowFinished()
{
	if (bIsAbilityEnding)
	{
		return;
	}

	RemoveInvincibleTag();
	TryFinishDodge();
}

void UADGameplayAbility_Dodge::HandlePerfectDodgeWindowFinished()
{
	if (bIsAbilityEnding)
	{
		return;
	}

	RemovePerfectDodgeTag();
	TryFinishDodge();
}

void UADGameplayAbility_Dodge::HandlePerfectDodgeEvent(FGameplayEventData Payload)
{
	if (bIsAbilityEnding || bPerfectDodgeTriggered)
	{
		return;
	}

	bPerfectDodgeTriggered = true;
	K2_OnPerfectDodgeTriggered(Payload);
}

bool UADGameplayAbility_Dodge::ActiveDodge(bool bHasInputDirection, FVector WorldDirection,
	FVector LocalDirection, FVector2D BlendSpaceInput)
{

	DodgeMontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
		this,
		TEXT("DodgeMontage"),
		DodgeAnimMontage,
		1.0f,
		NAME_None,
		false);

	if (DodgeMontageTask == nullptr)
	{
		return false;
	}
	DodgeMontageTask->ReadyForActivation();
	return true;
}
