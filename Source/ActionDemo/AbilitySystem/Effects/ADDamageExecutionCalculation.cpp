#include "AbilitySystem/Effects/ADDamageExecutionCalculation.h"

#include "AbilitySystem/Attributes/ADBaseAttributeSet.h"
#include "Core/Tags/ADGameplayTags.h"

struct FADDamageExecutionStatics
{
	DECLARE_ATTRIBUTE_CAPTUREDEF(AttackPower);
	DECLARE_ATTRIBUTE_CAPTUREDEF(Defense);

	FADDamageExecutionStatics()
	{
		DEFINE_ATTRIBUTE_CAPTUREDEF(UADBaseAttributeSet, AttackPower, Source, false);
		DEFINE_ATTRIBUTE_CAPTUREDEF(UADBaseAttributeSet, Defense, Target, false);
	}
};

static const FADDamageExecutionStatics& ADDamageExecutionStatics()
{
	static FADDamageExecutionStatics Statics;
	return Statics;
}

UADDamageExecutionCalculation::UADDamageExecutionCalculation()
{
	RelevantAttributesToCapture.Add(ADDamageExecutionStatics().AttackPowerDef);
	RelevantAttributesToCapture.Add(ADDamageExecutionStatics().DefenseDef);
}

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

void UADDamageExecutionCalculation::Execute_Implementation(
	const FGameplayEffectCustomExecutionParameters& ExecutionParams,
	FGameplayEffectCustomExecutionOutput& OutExecutionOutput) const
{
	const FGameplayEffectSpec& Spec = ExecutionParams.GetOwningSpec();

	FAggregatorEvaluateParameters EvaluationParameters;
	EvaluationParameters.SourceTags = Spec.CapturedSourceTags.GetAggregatedTags();
	EvaluationParameters.TargetTags = Spec.CapturedTargetTags.GetAggregatedTags();

	float AttackPower = 0.0f;
	ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(
		ADDamageExecutionStatics().AttackPowerDef,
		EvaluationParameters,
		AttackPower);

	float Defense = 0.0f;
	ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(
		ADDamageExecutionStatics().DefenseDef,
		EvaluationParameters,
		Defense);

	const float DamageScale = Spec.GetSetByCallerMagnitude(ADGameplayTags::Data_DamageScale, false, 1.0f);
	const float FinalDamage = CalculateDamage(AttackPower, Defense, DamageScale);
	if (FinalDamage <= 0.0f)
	{
		return;
	}

	OutExecutionOutput.AddOutputModifier(FGameplayModifierEvaluatedData(
		UADBaseAttributeSet::GetHealthAttribute(),
		EGameplayModOp::Additive,
		-FinalDamage));
}
