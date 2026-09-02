#include "Components/Combat/ADCombatCancelTypes.h"

#include "Core/Tags/ADGameplayTags.h"

FADCombatCancelRule::FADCombatCancelRule()
{
	RequiredWindowTag = ADGameplayTags::Window_Combo;
}

bool FADCombatSnapshot::MatchesActiveAction(const FGameplayTag& ActionTag, int32 ActionSerial) const
{
	return bHasActiveAction && CurrentActionTag.MatchesTagExact(ActionTag) &&
		(ActionSerial == INDEX_NONE || CurrentActionSerial == ActionSerial);
}

bool FADCombatSnapshot::MatchesLastCompletedAction(const FGameplayTag& ActionTag, int32 ActionSerial) const
{
	return LastCompletedActionTag.MatchesTagExact(ActionTag) && LastCompletedActionSerial == ActionSerial;
}

bool FADCombatSnapshot::IsCancelWindowActive(const FGameplayTag& WindowTag) const
{
	return WindowTag.IsValid() && ActiveCancelWindowTags.HasTagExact(WindowTag);
}

FADCombatCancelDecision FADCombatCancelResolver::Evaluate(
	const FADCombatCancelEvaluationSnapshot& Snapshot,
	const FADCombatCancelRequest& Request)
{
	FADCombatCancelDecision Decision;

	if (!Snapshot.CombatSnapshot.bHasActiveAction)
	{
		Decision.bCanActivateTarget = true;
		Decision.FailureReason = EADCancelFailureReason::NoActiveAction;
		return Decision;
	}

	if (Request.bForceCancel)
	{
		Decision.bCanActivateTarget = true;
		Decision.bShouldCancelCurrentAction = true;
		return Decision;
	}

	if (!Snapshot.bHasCurrentActionData)
	{
		Decision.FailureReason = EADCancelFailureReason::NoCurrentActionData;
		return Decision;
	}

	bool bFoundMatchingRule = false;
	bool bFoundRuleInTimeRange = false;
	bool bFoundRuleWithSatisfiedMechanicConditions = false;
	for (const FADCombatCancelRuleEvaluation& RuleEvaluation : Snapshot.CancelRules)
	{
		const FADCombatCancelRule& Rule = RuleEvaluation.Rule;
		if (!DoesCancelRuleMatchRequest(Rule, Request))
		{
			continue;
		}

		bFoundMatchingRule = true;
		if (Snapshot.CombatSnapshot.ActionElapsedTime < Rule.MinActionElapsedTime ||
			(Rule.MaxActionElapsedTime >= 0.0f && Snapshot.CombatSnapshot.ActionElapsedTime > Rule.MaxActionElapsedTime))
		{
			continue;
		}

		bFoundRuleInTimeRange = true;
		if (!RuleEvaluation.bOwnerConditionsSatisfied)
		{
			continue;
		}

		bFoundRuleWithSatisfiedMechanicConditions = true;
		const bool bWindowSatisfied = !Rule.bRequiresWindow ||
			(Rule.RequiredWindowTag.IsValid()
				? Snapshot.CombatSnapshot.IsCancelWindowActive(Rule.RequiredWindowTag)
				: !Snapshot.CombatSnapshot.ActiveCancelWindowTags.IsEmpty());
		const bool bBypassWindow = Request.bHighPriority && Rule.bAllowHighPriorityBypassWindow;
		if (!bWindowSatisfied && !bBypassWindow)
		{
			continue;
		}

		Decision.bCanActivateTarget = true;
		Decision.bShouldCancelCurrentAction = true;
		Decision.MatchedRule = Rule;
		return Decision;
	}

	if (!bFoundMatchingRule)
	{
		Decision.FailureReason = EADCancelFailureReason::NoMatchingRule;
	}
	else if (!bFoundRuleInTimeRange)
	{
		Decision.FailureReason = EADCancelFailureReason::OutsideActionTimeRange;
	}
	else if (!bFoundRuleWithSatisfiedMechanicConditions)
	{
		Decision.FailureReason = EADCancelFailureReason::MechanicConditionsNotMet;
	}
	else
	{
		Decision.FailureReason = EADCancelFailureReason::WindowNotOpen;
	}
	return Decision;
}

bool FADCombatCancelResolver::DoesCancelRuleMatchRequest(
	const FADCombatCancelRule& Rule,
	const FADCombatCancelRequest& Request)
{
	bool bHasAnyMatchField = false;

	if (Rule.InputTag.IsValid())
	{
		bHasAnyMatchField = true;
		if (!Request.InputTag.MatchesTagExact(Rule.InputTag))
		{
			return false;
		}
	}

	if (Rule.TargetAbilityTag.IsValid())
	{
		bHasAnyMatchField = true;
		if (!Request.TargetAbilityTag.MatchesTagExact(Rule.TargetAbilityTag))
		{
			return false;
		}
	}

	if (Rule.TargetAbilityClass != nullptr)
	{
		bHasAnyMatchField = true;
		if (Request.TargetAbilityClass == nullptr || !Request.TargetAbilityClass->IsChildOf(Rule.TargetAbilityClass))
		{
			return false;
		}
	}

	return bHasAnyMatchField;
}
