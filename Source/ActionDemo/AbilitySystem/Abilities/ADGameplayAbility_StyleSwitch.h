#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_AttackBase.h"
#include "ADGameplayAbility_StyleSwitch.generated.h"

class UGameplayEffect;

/**
 * 形态切换攻击 Ability 基类。
 * 通用攻击生命周期照常（Commit → 登记动作 → Montage → AD Attack Finished 结束），
 * 区别仅在于正常完成（AD Attack Finished 消费后、释放动作所有权前）会把角色形态 GE
 * 原子切换为 TargetStyleEffectClass。被打断或取消不切换，避免在攻击开始阶段就改变
 * 形态标签导致 StateTree 提前离开本状态。
 * 蓝图子类在 Defaults 中指定要进入的形态 GE（CommonStyle 或 BurstStyle）。
 */
UCLASS(Blueprintable, Abstract)
class ACTIONDEMO_API UADGameplayAbility_StyleSwitch : public UADGameplayAbility_AttackBase
{
	GENERATED_BODY()

public:
	UADGameplayAbility_StyleSwitch();

	/** 切换后要进入的形态 GE；由蓝图子类配置，供资产校验器读取。 */
	TSubclassOf<UGameplayEffect> GetTargetStyleEffectClass() const { return TargetStyleEffectClass; }

protected:
	//~ Begin UADGameplayAbility_AttackBase Interface
	virtual bool CanActivateAttackSpecialization(const FGameplayAbilityActorInfo* ActorInfo) const override;
	virtual void CleanupAttackSpecialization(bool bWasCancelled) override;
	//~ End UADGameplayAbility_AttackBase Interface

	/** 要进入的形态 GE（UADGameplayEffect_CommonStyle 或 UADGameplayEffect_BurstStyle）。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|StyleSwitch")
	TSubclassOf<UGameplayEffect> TargetStyleEffectClass;
};
