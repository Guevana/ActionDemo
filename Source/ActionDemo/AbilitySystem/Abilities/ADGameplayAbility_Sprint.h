#pragma once

#include "CoreMinimal.h"
#include "ActiveGameplayEffectHandle.h"
#include "AbilitySystem/Abilities/ADGameplayAbility.h"
#include "ADGameplayAbility_Sprint.generated.h"

class UADGameplayEffect_Sprint;

/**
 * 疾跑 Ability。
 * 按下输入激活后应用疾跑 GE（提高 MoveSpeed），Ability 保持活跃直到松开输入被取消；
 * 取消时移除 GE，使 MoveSpeed 回落到步行速度。
 */
UCLASS(Blueprintable)
class ACTIONDEMO_API UADGameplayAbility_Sprint : public UADGameplayAbility
{
	GENERATED_BODY()

public:
	UADGameplayAbility_Sprint();

	virtual void ActivateAbility(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		bool bReplicateEndAbility,
		bool bWasCancelled) override;

	TSubclassOf<UADGameplayEffect_Sprint> GetSprintEffectClass() const { return SprintEffectClass; }
	float GetSprintSpeedBonus() const { return SprintSpeedBonus; }

protected:
	/** 疾跑时应用的加速 GE；数值经 Data.SprintSpeedBonus SetByCaller 注入。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Sprint")
	TSubclassOf<UADGameplayEffect_Sprint> SprintEffectClass;

	/** 相对步行速度的加数值（厘米/秒）。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Sprint", meta = (ClampMin = "0.0", Units = "cm/s"))
	float SprintSpeedBonus = 400.0f;

	/** 疾跑 GE 的可移除句柄；Ability 常驻期间持有，EndAbility 时移除。 */
	FActiveGameplayEffectHandle ActiveSprintEffectHandle;
};
