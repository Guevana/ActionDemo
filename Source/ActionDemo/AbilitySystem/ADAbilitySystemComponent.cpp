#include "AbilitySystem/ADAbilitySystemComponent.h"
#include "Core/ADLog.h"

#include "AbilitySystem/Abilities/ADGameplayAbility.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_AerialAttackBase.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_AttackBase.h"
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
	const UADGameplayAbility_AerialAttackBase* TargetAerialCDO = Cast<UADGameplayAbility_AerialAttackBase>(AbilityCDO);
	EADAerialResolvedEntry ResolvedAerialEntry = EADAerialResolvedEntry::Denied;

	// 必须先做目标自身的可激活预检，再取消旧动作；否则被空连锁定或标签阻挡的目标会误杀当前攻击。
	if (AbilitySpec.Ability == nullptr
		|| !AbilitySpec.Ability->CanActivateAbility(AbilitySpec.Handle, AbilityActorInfo.Get()))
	{
		return false;
	}

	// Commit 级预检（冷却/消耗等）：先于取消旧动作确认目标 Ability 真能提交，
	// 避免"先取消旧动作、随后 Commit 失败"导致旧动作被白白取消且无法恢复。
	if (AbilityCDO == nullptr || !AbilityCDO->CanCommitAbility(AbilitySpec.Handle, AbilityActorInfo.Get()))
	{
		return false;
	}

	if (TargetAerialCDO != nullptr)
	{
		if (AerialComponent == nullptr)
		{
			return false;
		}
		ResolvedAerialEntry = AerialComponent->ResolveAerialEntry(
			TargetAerialCDO->GetEntryPolicy(), TargetAerialCDO->GetComboFamilyTag());
		if (ResolvedAerialEntry == EADAerialResolvedEntry::Denied
			|| (ResolvedAerialEntry == EADAerialResolvedEntry::Continue
				&& (CombatComponent == nullptr || !CombatComponent->HasActiveAction())))
		{
			return false;
		}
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
			if (TargetAerialCDO != nullptr
				&& ResolvedAerialEntry == EADAerialResolvedEntry::Continue
				&& AerialComponent != nullptr)
			{
				PreparedOutgoingAerialSerial = AerialComponent->GetSnapshot().ActiveActionSerial;
				if (!AerialComponent->PrepareAerialHandoff(
					PreparedOutgoingAerialSerial,
					TargetAerialCDO->GetComboFamilyTag()))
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

bool UADAbilitySystemComponent::CancelAbilityByInputTag(const FGameplayTag& InputTag)
{
	if (!InputTag.IsValid())
	{
		return false;
	}

	TArray<FGameplayAbilitySpecHandle> AbilityHandlesToCancel;

	for (const FGameplayAbilitySpec& AbilitySpec : GetActivatableAbilities())
	{
		const UADGameplayAbility* AbilityCDO = Cast<UADGameplayAbility>(AbilitySpec.Ability);
		if (!AbilitySpec.IsActive() || AbilityCDO == nullptr || !AbilityCDO->InputTag.MatchesTagExact(InputTag))
		{
			continue;
		}

		AbilityHandlesToCancel.Add(AbilitySpec.Handle);
	}

	for (const FGameplayAbilitySpecHandle& AbilityHandle : AbilityHandlesToCancel)
	{
		CancelAbilityHandle(AbilityHandle);
	}

	return !AbilityHandlesToCancel.IsEmpty();
}
