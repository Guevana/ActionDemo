#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/ADGameplayAbility.h"
#include "Abilities/GameplayAbilityTypes.h"
#include "ADGameplayAbility_HitReact.generated.h"

class UAbilityTask_PlayMontageAndWait;
class UAbilityTask_WaitDelay;
class UAnimMontage;

/**
 * 默认受击反应 Ability。
 * 只消费反应事件并驱动硬直/Montage；不读取属性、不应用 GE、不生成伤害结果。
 */
UCLASS(Blueprintable)
class ACTIONDEMO_API UADGameplayAbility_HitReact : public UADGameplayAbility
{
	GENERATED_BODY()

public:
	UADGameplayAbility_HitReact();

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

protected:
	/** 受击硬直持续时间。为 0 时反应立即结束。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|HitReact", meta = (ClampMin = "0.0"))
	float HitReactDuration = 0.35f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|HitReact")
	TObjectPtr<UAnimMontage> HitReactMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|HitReact", meta = (ClampMin = "0.0"))
	float HitReactMontageRate = 1.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|HitReact")
	bool bCancelActiveAttackOnHit = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|HitReact")
	bool bStopMovementOnHit = true;

	void BeginHitReact(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayEventData* TriggerEventData, float DamageAmount);
	void StopActiveMovement(const FGameplayAbilityActorInfo* ActorInfo) const;
	void PlayHitReactMontage();

	UFUNCTION()
	void HandleHitReactFinished();

	UFUNCTION()
	void HandleHitReactMontageAborted();

	UFUNCTION(BlueprintImplementableEvent, Category = "ActionDemo|HitReact", meta = (DisplayName = "On Hit React Started"))
	void K2_OnHitReactStarted(const FGameplayEventData& TriggerEventData, float DamageAmount);

	UFUNCTION(BlueprintImplementableEvent, Category = "ActionDemo|HitReact", meta = (DisplayName = "On Hit React Ended"))
	void K2_OnHitReactEnded(float DamageAmount, bool bWasCancelled);

	bool bHitReactActive = false;
	float ActiveHitReactDamage = 0.0f;

	UPROPERTY()
	TObjectPtr<UAbilityTask_WaitDelay> HitReactDelayTask;

	UPROPERTY()
	TObjectPtr<UAbilityTask_PlayMontageAndWait> HitReactMontageTask;
};
