#include "AbilitySystem/ADAbilitySystemComponent.h"
#include "Core/ADLog.h"

#include "AbilitySystem/Abilities/ADGameplayAbility.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_AttackBase.h"
#include "AbilitySystem/Data/ADCombatActionData.h"
#include "Character/Base/ADCharacterBase.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Components/Combat/ADAerialCombatComponent.h"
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
	UADAerialCombatComponent* AerialComponent = Character != nullptr ? Character->GetAerialCombatComponent() : nullptr;
	const UADGameplayAbility_AttackBase* TargetAttackCDO = Cast<UADGameplayAbility_AttackBase>(AbilityCDO);
	const FADAerialActionSettings* TargetAerialSettings = TargetAttackCDO != nullptr && TargetAttackCDO->ActionData != nullptr
		? &TargetAttackCDO->ActionData->AerialSettings
		: nullptr;

	// 必须先做目标自身的可激活预检，再取消旧动作；否则被空连锁定或标签阻挡的目标会误杀当前攻击。
	if (AbilitySpec.Ability == nullptr
		|| !AbilitySpec.Ability->CanActivateAbility(AbilitySpec.Handle, AbilityActorInfo.Get()))
	{
		return false;
	}

	if (TargetAerialSettings != nullptr && TargetAerialSettings->IsAerialAction()
		&& (AerialComponent == nullptr || !AerialComponent->CanBeginAerialAction(*TargetAerialSettings)))
	{
		return false;
	}

	int32 PreparedOutgoingAerialSerial = INDEX_NONE;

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
			if (TargetAerialSettings != nullptr
				&& TargetAerialSettings->Role == EADAerialActionRole::ContinueCombo
				&& AerialComponent != nullptr)
			{
				PreparedOutgoingAerialSerial = AerialComponent->GetSnapshot().ActiveActionSerial;
				if (!AerialComponent->PrepareAerialHandoff(
					PreparedOutgoingAerialSerial,
					TargetAerialSettings->ComboFamilyTag))
				{
					return false;
				}
			}

			CombatComponent->SetPendingCancelBlendOutOverride(CancelDecision.MatchedRule.OverrideCancelMontageBlendOutTime);
			CancelActiveAttackAbilities();
		}
	}

	const bool bActivated = TryActivateAbility(AbilitySpec.Handle);
	if (!bActivated && PreparedOutgoingAerialSerial != INDEX_NONE && AerialComponent != nullptr)
	{
		AerialComponent->AbortAerialHandoff(PreparedOutgoingAerialSerial);
	}
	return bActivated;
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
