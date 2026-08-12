#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/ADGameplayAbility.h"
#include "Abilities/GameplayAbilityTypes.h"
#include "Components/Combat/ADCombatHitTypes.h"
#include "ADGameplayAbility_ReceiveHit.generated.h"

class UAbilityTask_PlayMontageAndWait;
class UAbilityTask_WaitDelay;
class UAnimMontage;
class UGameplayEffect;

/**
 * 将已结算伤害映射到一个反应事件。具体 Reaction Ability 只需监听该事件，
 * 因而添加表现或新的反应种类不必修改伤害结算主流程。
 */
USTRUCT(BlueprintType)
struct FADHitReactionMapping
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|HitReaction")
	FGameplayTag ReactionEventTag;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|HitReaction", meta = (ClampMin = "0.0"))
	float MinimumDamage = 0.0f;

	/** 死亡伤害默认不进入硬直；需要死亡反应时可显式打开。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|HitReaction")
	bool bAllowKillingBlow = false;
};

/**
 * 标准伤害接收 Ability。
 * 由 Event.Hit.Confirm 触发，只负责生成请求、结算结果、应用 GE 并分发反应事件；
 * 具体硬直/Montage 由 UADGameplayAbility_HitReact 等 Reaction Ability 自行消费。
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

	/** 按顺序选择第一条满足阈值的反应；为空时回退 Event.Hit.React。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|HitReaction")
	TArray<FADHitReactionMapping> ReactionMappings;

	/** 对自身应用已结算伤害 GE，并返回明确结果。 */
	FADDamageResult ApplyDamageEffect(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		const FGameplayEventData* TriggerEventData) const;

	FGameplayTag SelectReactionEventTag(const FADDamageResult& DamageResult) const;

	void DispatchReaction(
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayEventData* TriggerEventData,
		const FADDamageResult& DamageResult) const;

	TSubclassOf<UGameplayEffect> ResolveDamageEffectClass(const FGameplayEventData* TriggerEventData) const;

	UFUNCTION(BlueprintImplementableEvent, Category = "ActionDemo|Hit", meta = (DisplayName = "On Hit Received"))
	void K2_OnHitReceived(const FGameplayEventData& TriggerEventData, float DamageAmount);
};
