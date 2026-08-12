#include "Tree/StateTree/Conditions/ADStateTreeCondition_CombatCurrentAction.h"

#include "Character/Base/ADCharacterBase.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Tree/StateTree/ADStateTreeContextHelpers.h"
#include "StateTreeExecutionContext.h"

bool UADStateTreeCondition_CombatCurrentAction::TestCondition(FStateTreeExecutionContext& Context) const
{
	const AADCharacterBase* Character = ADStateTreeContextHelpers::ResolveCharacter(GetOwnerActor(Context));
	if (Character == nullptr || Character->GetCombatComponent() == nullptr)
	{
		return false;
	}

	const FADCombatSnapshot CombatSnapshot = Character->GetCombatComponent()->GetCombatSnapshot();
	switch (Mode)
	{
	case EADCombatCurrentActionConditionMode::HasAnyAction:
		return CombatSnapshot.bHasActiveAction;
	case EADCombatCurrentActionConditionMode::HasNoAction:
		return !CombatSnapshot.bHasActiveAction;
	case EADCombatCurrentActionConditionMode::MatchesExpectedTag:
		return CombatSnapshot.CurrentActionTag.MatchesTagExact(ExpectedActionTag);
	case EADCombatCurrentActionConditionMode::InCancelWindow:
		return CombatSnapshot.bInComboWindow;
	case EADCombatCurrentActionConditionMode::NotInCancelWindow:
		return !CombatSnapshot.bInComboWindow;
	default:
		return false;
	}
}
