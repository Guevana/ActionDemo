#pragma once

#include "CoreMinimal.h"
#include "Components/Combat/ADCombatHitTypes.h"
#include "GameplayEffectExecutionCalculation.h"
#include "ADDamageExecutionCalculation.generated.h"

/**
 * 默认伤害执行计算。
 * 来源攻击力和目标防御在此处进入公式。
 */
UCLASS()
class ACTIONDEMO_API UADDamageExecutionCalculation : public UGameplayEffectExecutionCalculation
{
	GENERATED_BODY()

public:
	UADDamageExecutionCalculation();

	/**
	 * 计算当前版本的最终伤害。保持为无状态入口，供执行计算与边界自动化测试共用，
	 * 避免测试复制一份可能漂移的公式。
	 */
	static float CalculateDamage(float AttackPower, float Defense, float DamageScale);

	/**
	 * 将伤害请求转为不可变结果；这是 ReceiveHit 与 GE 执行共同依赖的唯一公式边界。
	 * 该函数不读取 ASC 或 Health，便于测试和重放。
	 */
	static FADDamageResult EvaluateDamageRequest(const FADDamageRequest& DamageRequest);

	virtual void Execute_Implementation(
		const FGameplayEffectCustomExecutionParameters& ExecutionParams,
		FGameplayEffectCustomExecutionOutput& OutExecutionOutput) const override;
};
