#include "AbilitySystem/ADAbilitySystemComponent.h"
#include "Core/ADLog.h"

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

	return TryActivateFirstMatchingSpec(
		[&InputTag](const UADGameplayAbility& Ability) { return Ability.InputTag.MatchesTagExact(InputTag); },
		InputTag,
		bHighPriorityCancelInput,
		/*bCancelWhenActiveAndRepeatable=*/true);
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

	return TryActivateFirstMatchingSpec(
		[&ActionTag](const UADGameplayAbility& Ability) { return Ability.AbilityTag.MatchesTagExact(ActionTag); },
		SourceInputTag,
		bHighPriorityCancelInput,
		/*bCancelWhenActiveAndRepeatable=*/false);
}

bool UADAbilitySystemComponent::TryActivateFirstMatchingSpec(
	TFunctionRef<bool(const UADGameplayAbility&)> Predicate,
	const FGameplayTag& SourceInputTag,
	bool bHighPriorityCancelInput,
	bool bCancelWhenActiveAndRepeatable)
{
	for (FGameplayAbilitySpec& AbilitySpec : GetActivatableAbilities())
	{
		const UADGameplayAbility* AbilityCDO = Cast<UADGameplayAbility>(AbilitySpec.Ability);
		if (AbilityCDO == nullptr || !Predicate(*AbilityCDO))
		{
			continue;
		}

		if (bCancelWhenActiveAndRepeatable && AbilitySpec.IsActive() && AbilityCDO->bCancelAbilityOnRepeatedInput)
		{
			CancelAbilityHandle(AbilitySpec.Handle);
			return true;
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
				LogActionDemo,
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
