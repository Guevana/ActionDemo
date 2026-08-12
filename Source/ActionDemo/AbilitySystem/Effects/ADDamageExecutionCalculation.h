#pragma once

#include "CoreMinimal.h"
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

	virtual void Execute_Implementation(
		const FGameplayEffectCustomExecutionParameters& ExecutionParams,
		FGameplayEffectCustomExecutionOutput& OutExecutionOutput) const override;
};
