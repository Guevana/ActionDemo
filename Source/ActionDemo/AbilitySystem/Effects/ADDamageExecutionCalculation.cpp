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

	// R8 主链路已在 ReceiveHit 的公式边界生成明确结果并经 SetByCaller 传入。
	// 为已有 GE 资产保留无 Data.DamageAmount 时的兼容回退，不能让旧内容静默失效。
	const float ExplicitDamageAmount = Spec.GetSetByCallerMagnitude(ADGameplayTags::Data_DamageAmount, false, -1.0f);
	const float DamageScale = Spec.GetSetByCallerMagnitude(ADGameplayTags::Data_DamageScale, false, 1.0f);
	const float FinalDamage = ExplicitDamageAmount >= 0.0f
		? ExplicitDamageAmount
		: CalculateDamage(AttackPower, Defense, DamageScale);
	if (FinalDamage <= 0.0f)
	{
		return;
	}

	OutExecutionOutput.AddOutputModifier(FGameplayModifierEvaluatedData(
		UADBaseAttributeSet::GetHealthAttribute(),
		EGameplayModOp::Additive,
		-FinalDamage));
}
