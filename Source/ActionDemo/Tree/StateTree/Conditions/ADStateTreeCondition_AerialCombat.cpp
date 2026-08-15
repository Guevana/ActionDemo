#include "Tree/StateTree/Conditions/ADStateTreeCondition_AerialCombat.h"

#include "Character/Base/ADCharacterBase.h"
#include "Components/Combat/ADAerialCombatComponent.h"
#include "StateTreeExecutionContext.h"
#include "Tree/StateTree/ADStateTreeContextHelpers.h"

bool UADStateTreeCondition_AerialCombat::TestCondition(FStateTreeExecutionContext& Context) const
{
	const AADCharacterBase* Character = ADStateTreeContextHelpers::ResolveCharacter(GetOwnerActor(Context));
	const UADAerialCombatComponent* AerialComponent = Character != nullptr ? Character->GetAerialCombatComponent() : nullptr;
	if (AerialComponent == nullptr)
	{
		return false;
	}

	const FADAerialCombatSnapshot Snapshot = AerialComponent->GetSnapshot();
	switch (Mode)
	{
	case EADAerialCombatConditionMode::CanStartCombo:
		return AerialComponent->CanStartAerialCombo();
	case EADAerialCombatConditionMode::CanContinueCombo:
		return AerialComponent->CanContinueAerialCombo(ComboFamilyTag);
	case EADAerialCombatConditionMode::MatchesComboFamily:
		return Snapshot.MatchesComboFamily(ComboFamilyTag);
	case EADAerialCombatConditionMode::IsDescendingOrLocked:
		return Snapshot.IsDescendingOrLocked();
	default:
		return false;
	}
}
