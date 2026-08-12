#include "AbilitySystem/Effects/ADDamageExecutionCalculation.h"

#include "AbilitySystem/Attributes/ADBaseAttributeSet.h"
#include "Core/Tags/ADGameplayTags.h"

float UADDamageExecutionCalculation::CalculateDamage(float AttackPower, float Defense, float DamageScale)
{
	const float ClampedAttackPower = FMath::Max(0.0f, AttackPower);
	const float ClampedDamageScale = FMath::Max(0.0f, DamageScale);
	if (ClampedAttackPower <= 0.0f || ClampedDamageScale <= 0.0f)
	{
		return 0.0f;
	}

	const float ScaledAttackPower = ClampedAttackPower * ClampedDamageScale;
	return FMath::Max(1.0f, ScaledAttackPower - FMath::Max(0.0f, Defense));
}

FADDamageResult UADDamageExecutionCalculation::EvaluateDamageRequest(const FADDamageRequest& DamageRequest)
{
	FADDamageResult DamageResult;
	DamageResult.Request = DamageRequest;
	DamageResult.FinalDamage = CalculateDamage(
		DamageRequest.AttackPower,
		DamageRequest.Defense,
		DamageRequest.DamageScale);
	DamageResult.bHasDamage = DamageResult.FinalDamage > 0.0f;
	return DamageResult;
}

void UADDamageExecutionCalculation::Execute_Implementation(
	const FGameplayEffectCustomExecutionParameters& ExecutionParams,
	FGameplayEffectCustomExecutionOutput& OutExecutionOutput) const
{
	const FGameplayEffectSpec& Spec = ExecutionParams.GetOwningSpec();

	const float FinalDamage = Spec.GetSetByCallerMagnitude(ADGameplayTags::Data_DamageAmount, false, 0.0f);
	if (FinalDamage <= 0.0f)
	{
		return;
	}

	OutExecutionOutput.AddOutputModifier(FGameplayModifierEvaluatedData(
		UADBaseAttributeSet::GetHealthAttribute(),
		EGameplayModOp::Additive,
		-FinalDamage));
}
