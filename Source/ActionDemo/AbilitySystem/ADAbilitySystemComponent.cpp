#include "AbilitySystem/ADAbilitySystemComponent.h"

#include "AbilitySystem/Abilities/ADGameplayAbility.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_AttackBase.h"
#include "Character/Base/ADCharacterBase.h"
#include "Components/Combat/ADCombatComponent.h"
#include "GameplayAbilitySpec.h"

bool UADAbilitySystemComponent::TryActivateAbilityByInputTag(const FGameplayTag& InputTag, bool bHighPriorityCancelInput)
{
	if (!InputTag.IsValid())
	{
		return false;
	}

	for (FGameplayAbilitySpec& AbilitySpec : GetActivatableAbilities())
	{
		const UADGameplayAbility* AbilityCDO = Cast<UADGameplayAbility>(AbilitySpec.Ability);
		if (AbilityCDO == nullptr || !AbilityCDO->InputTag.MatchesTagExact(InputTag))
		{
			continue;
		}

		if (AbilitySpec.IsActive() && AbilityCDO->bCancelAbilityOnRepeatedInput)
		{
			CancelAbilityHandle(AbilitySpec.Handle);
			return true;
		}

		if (TryActivateAbilitySpecWithCancelCheck(AbilitySpec, InputTag, bHighPriorityCancelInput))
		{
			return true;
		}
	}

	return false;
}

bool UADAbilitySystemComponent::TryActivateGrantedAbilityByClass(
	TSubclassOf<UGameplayAbility> AbilityClass,
	const FGameplayTag& SourceInputTag,
	bool bHighPriorityCancelInput)
{
	if (!AbilityClass)
	{
		return false;
	}

	for (FGameplayAbilitySpec& AbilitySpec : GetActivatableAbilities())
	{
		if (AbilitySpec.Ability == nullptr || AbilitySpec.Ability->GetClass() != AbilityClass)
		{
			continue;
		}

		if (TryActivateAbilitySpecWithCancelCheck(AbilitySpec, SourceInputTag, bHighPriorityCancelInput))
		{
			return true;
		}
	}

	return false;
}

bool UADAbilitySystemComponent::TryActivateGrantedAbilityByActionTag(
	const FGameplayTag& ActionTag,
	const FGameplayTag& SourceInputTag,
	bool bHighPriorityCancelInput)
{
	if (!ActionTag.IsValid())
	{
		return false;
	}

	for (FGameplayAbilitySpec& AbilitySpec : GetActivatableAbilities())
	{
		const UADGameplayAbility* AbilityCDO = Cast<UADGameplayAbility>(AbilitySpec.Ability);
		if (AbilityCDO == nullptr || !AbilityCDO->AbilityTag.MatchesTagExact(ActionTag))
		{
			continue;
		}

		if (TryActivateAbilitySpecWithCancelCheck(AbilitySpec, SourceInputTag, bHighPriorityCancelInput))
		{
			return true;
		}
	}

	return false;
}

bool UADAbilitySystemComponent::TryActivateAbilitySpecWithCancelCheck(
	FGameplayAbilitySpec& AbilitySpec,
	const FGameplayTag& SourceInputTag,
	bool bHighPriorityCancelInput)
{
	const UADGameplayAbility* AbilityCDO = Cast<UADGameplayAbility>(AbilitySpec.Ability);
	const AADCharacterBase* Character = Cast<AADCharacterBase>(GetAvatarActor());
	UADCombatComponent* CombatComponent = Character != nullptr ? Character->GetCombatComponent() : nullptr;

	if (CombatComponent != nullptr && CombatComponent->HasActiveAction() && AbilityCDO != nullptr && AbilityCDO->bRequiresActionCancelRule)
	{
		FADCombatCancelRequest CancelRequest;
		CancelRequest.InputTag = SourceInputTag;
		CancelRequest.TargetAbilityClass = AbilitySpec.Ability != nullptr ? AbilitySpec.Ability->GetClass() : nullptr;
		CancelRequest.TargetAbilityTag = AbilityCDO != nullptr ? AbilityCDO->AbilityTag : FGameplayTag();
		CancelRequest.bHighPriority = bHighPriorityCancelInput;

		const FADCombatCancelDecision CancelDecision = CombatComponent->EvaluateCancelRequest(CancelRequest);
		if (!CancelDecision.bCanActivateTarget)
		{
			UE_LOG(
				LogTemp,
				Verbose,
				TEXT("[ActionDemo] Ability activation rejected by cancel rule. SourceInput=%s TargetAbility=%s Failure=%d"),
				*SourceInputTag.ToString(),
				*GetNameSafe(AbilitySpec.Ability),
				static_cast<int32>(CancelDecision.FailureReason));
			return false;
		}

		if (CancelDecision.bShouldCancelCurrentAction)
		{
			CombatComponent->SetPendingCancelBlendOutOverride(CancelDecision.MatchedRule.OverrideCancelMontageBlendOutTime);
			CancelActiveAttackAbilities();
		}
	}

	return TryActivateAbility(AbilitySpec.Handle);
}

bool UADAbilitySystemComponent::CancelActiveAttackAbilities()
{
	TArray<FGameplayAbilitySpecHandle> AttackAbilityHandlesToCancel;

	for (const FGameplayAbilitySpec& AbilitySpec : GetActivatableAbilities())
	{
		if (!AbilitySpec.IsActive() || AbilitySpec.Ability == nullptr || !AbilitySpec.Ability->IsA(UADGameplayAbility_AttackBase::StaticClass()))
		{
			continue;
		}

		AttackAbilityHandlesToCancel.Add(AbilitySpec.Handle);
	}

	for (const FGameplayAbilitySpecHandle& AbilityHandle : AttackAbilityHandlesToCancel)
	{
		CancelAbilityHandle(AbilityHandle);
	}

	return !AttackAbilityHandlesToCancel.IsEmpty();
}
