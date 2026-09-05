#include "Tree/StateTree/Conditions/ADStateTreeCondition_AbilityMechanics.h"
#include "AbilitySystem/Abilities/ADGameplayAbility.h"
#include "AbilitySystem/ADAbilitySystemComponent.h"
#include "Character/Base/ADCharacterBase.h"
#include "Tree/StateTree/ADStateTreeContextHelpers.h"
#include "StateTreeExecutionContext.h"
bool UADStateTreeCondition_AbilityMechanics::TestCondition(FStateTreeExecutionContext& Context) const
{
	const auto* Character = ADStateTreeContextHelpers::ResolveCharacter(GetOwnerActor(Context));
	return Character && AbilityClass && AbilityClass.GetDefaultObject()->ActivationConditions.Evaluate(Character->GetADAbilitySystemComponent());
}
