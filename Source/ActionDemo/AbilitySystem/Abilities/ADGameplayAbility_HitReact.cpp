#include "AbilitySystem/Abilities/ADGameplayAbility_HitReact.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystem/ADAbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Character/Base/ADCharacterBase.h"
#include "Core/Tags/ADGameplayTags.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"

UADGameplayAbility_HitReact::UADGameplayAbility_HitReact()
{
	AbilityTag = ADGameplayTags::Ability_Hit_React;
	bRetriggerInstancedAbility = true;
	ActivationBlockedTags.AddTag(ADGameplayTags::State_Dead);

	FAbilityTriggerData HitReactTrigger;
	HitReactTrigger.TriggerTag = ADGameplayTags::Event_Hit_React;
	HitReactTrigger.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
	AbilityTriggers.Add(HitReactTrigger);
}

void UADGameplayAbility_HitReact::ActivateAbility(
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

	const float DamageAmount = TriggerEventData != nullptr ? FMath::Max(0.0f, TriggerEventData->EventMagnitude) : 0.0f;
	if (DamageAmount <= 0.0f || HitReactDuration <= 0.0f ||
		ActorInfo == nullptr || ActorInfo->AbilitySystemComponent == nullptr ||
		ActorInfo->AbilitySystemComponent->HasMatchingGameplayTag(ADGameplayTags::State_Dead))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		return;
	}

	BeginHitReact(ActorInfo, TriggerEventData, DamageAmount);
}

void UADGameplayAbility_HitReact::EndAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility,
	bool bWasCancelled)
{
	if (bHitReactActive)
	{
		if (ActorInfo != nullptr && ActorInfo->AbilitySystemComponent != nullptr)
		{
			ActorInfo->AbilitySystemComponent->RemoveLooseGameplayTag(ADGameplayTags::State_Hit_React);
		}
		K2_OnHitReactEnded(ActiveHitReactDamage, bWasCancelled);
	}

	bHitReactActive = false;
	ActiveHitReactDamage = 0.0f;
	HitReactDelayTask = nullptr;
	HitReactMontageTask = nullptr;
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UADGameplayAbility_HitReact::BeginHitReact(
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayEventData* TriggerEventData,
	float DamageAmount)
{
	if (HitReactDelayTask != nullptr)
	{
		HitReactDelayTask->EndTask();
		HitReactDelayTask = nullptr;
	}
	if (HitReactMontageTask != nullptr)
	{
		HitReactMontageTask->EndTask();
		HitReactMontageTask = nullptr;
	}

	if (bCancelActiveAttackOnHit)
	{
		if (UADAbilitySystemComponent* ADASC = Cast<UADAbilitySystemComponent>(ActorInfo->AbilitySystemComponent.Get()))
		{
			ADASC->CancelActiveAttackAbilities();
		}
	}
	if (bStopMovementOnHit)
	{
		StopActiveMovement(ActorInfo);
	}

	ActorInfo->AbilitySystemComponent->AddLooseGameplayTag(ADGameplayTags::State_Hit_React);
	bHitReactActive = true;
	ActiveHitReactDamage = DamageAmount;
	if (TriggerEventData != nullptr)
	{
		K2_OnHitReactStarted(*TriggerEventData, DamageAmount);
	}
	PlayHitReactMontage();

	HitReactDelayTask = UAbilityTask_WaitDelay::WaitDelay(this, HitReactDuration);
	if (HitReactDelayTask == nullptr)
	{
		EndAbility(CurrentSpecHandle, GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
		return;
	}
	HitReactDelayTask->OnFinish.AddDynamic(this, &UADGameplayAbility_HitReact::HandleHitReactFinished);
	HitReactDelayTask->ReadyForActivation();
}

void UADGameplayAbility_HitReact::StopActiveMovement(const FGameplayAbilityActorInfo* ActorInfo) const
{
	AADCharacterBase* Character = ActorInfo != nullptr ? Cast<AADCharacterBase>(ActorInfo->AvatarActor.Get()) : nullptr;
	if (Character == nullptr)
	{
		return;
	}
	if (UCharacterMovementComponent* MovementComponent = Character->GetCharacterMovement())
	{
		MovementComponent->StopMovementImmediately();
	}
	if (AController* Controller = Character->GetController())
	{
		Controller->StopMovement();
	}
}

void UADGameplayAbility_HitReact::PlayHitReactMontage()
{
	if (HitReactMontage == nullptr)
	{
		return;
	}
	HitReactMontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
		this, TEXT("HitReactMontage"), HitReactMontage, HitReactMontageRate, NAME_None, true);
	if (HitReactMontageTask == nullptr)
	{
		return;
	}
	HitReactMontageTask->OnInterrupted.AddDynamic(this, &UADGameplayAbility_HitReact::HandleHitReactMontageAborted);
	HitReactMontageTask->OnCancelled.AddDynamic(this, &UADGameplayAbility_HitReact::HandleHitReactMontageAborted);
	HitReactMontageTask->ReadyForActivation();
}

void UADGameplayAbility_HitReact::HandleHitReactFinished()
{
	if (!bIsAbilityEnding)
	{
		EndAbility(CurrentSpecHandle, GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
	}
}

void UADGameplayAbility_HitReact::HandleHitReactMontageAborted()
{
	if (!bIsAbilityEnding)
	{
		EndAbility(CurrentSpecHandle, GetCurrentActorInfo(), GetCurrentActivationInfo(), true, true);
	}
}
