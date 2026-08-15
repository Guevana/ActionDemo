#include "AbilitySystem/Effects/ADGameplayEffect_Sprint.h"

#include "AbilitySystem/Attributes/ADBaseAttributeSet.h"
#include "Core/Tags/ADGameplayTags.h"

UADGameplayEffect_Sprint::UADGameplayEffect_Sprint()
{
	DurationPolicy = EGameplayEffectDurationType::Infinite;

	FSetByCallerFloat SetByCallerMagnitude;
	SetByCallerMagnitude.DataTag = ADGameplayTags::Data_SprintSpeedBonus;

	FGameplayModifierInfo MoveSpeedModifier;
	MoveSpeedModifier.Attribute = UADBaseAttributeSet::GetMoveSpeedAttribute();
	MoveSpeedModifier.ModifierOp = EGameplayModOp::Additive;
	MoveSpeedModifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(SetByCallerMagnitude);
	Modifiers.Add(MoveSpeedModifier);
}
