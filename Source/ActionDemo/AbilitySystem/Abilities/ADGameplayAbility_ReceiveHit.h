#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/ADGameplayAbility.h"
#include "Abilities/GameplayAbilityTypes.h"
#include "Components/Combat/ADCombatHitTypes.h"
#include "ADGameplayAbility_ReceiveHit.generated.h"

class UGameplayEffect;

/**
 * 标准伤害接收 Ability。
 * 由 Event.Hit.Confirm 触发，只负责生成请求、结算结果与应用 GE。
 * 实现 Hit Receiver 的目标接收 FADResolvedCombatHit；未实现接口的目标只结算伤害。
 */
UCLASS(Blueprintable)
class ACTIONDEMO_API UADGameplayAbility_ReceiveHit : public UADGameplayAbility
{
	GENERATED_BODY()

public:
	UADGameplayAbility_ReceiveHit();

	virtual void ActivateAbility(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		const FGameplayEventData* TriggerEventData) override;

protected:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Hit")
	TSubclassOf<UGameplayEffect> DefaultDamageEffectClass;

	/** 对自身应用已结算伤害 GE，并返回明确结果。 */
	FADDamageResult ApplyDamageEffect(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		const FGameplayEventData* TriggerEventData) const;

	TSubclassOf<UGameplayEffect> ResolveDamageEffectClass(const FGameplayEventData* TriggerEventData) const;

	UFUNCTION(BlueprintImplementableEvent, Category = "ActionDemo|Hit", meta = (DisplayName = "On Hit Received"))
	void K2_OnHitReceived(const FGameplayEventData& TriggerEventData, float DamageAmount);
};
