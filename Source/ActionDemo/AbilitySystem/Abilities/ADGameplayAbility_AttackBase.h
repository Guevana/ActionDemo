#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/ADGameplayAbility.h"
#include "ADGameplayAbility_AttackBase.generated.h"

class UAbilityTask_PlayMontageAndWait;
class UAbilityTask_WaitDelay;
class UAbilityTask_WaitGameplayEvent;
class UADCombatActionData;

/**
 * 攻击类 Ability 通用基类。
 * C++ 负责攻击 Ability 的公共生命周期，取消窗口时机由动画通知状态驱动。
 */
UCLASS(Blueprintable, Abstract)
class ACTIONDEMO_API UADGameplayAbility_AttackBase : public UADGameplayAbility
{
	GENERATED_BODY()

public:
	UADGameplayAbility_AttackBase();

	virtual bool CanActivateAbility(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags = nullptr,
		const FGameplayTagContainer* TargetTags = nullptr,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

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

	/** 攻击 Ability 可驱动的数据配置。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Attack")
	TObjectPtr<UADCombatActionData> ActionData;

protected:
	/** 尝试把当前锁定目标写入 Motion Warping Target；无有效目标时会清理同名 Target。 */
	bool TryUpdateLockOnWarpTarget();

	void ClearLockOnWarpTarget() const;

	bool IsValidLockOnWarpTarget(const AActor* TargetActor) const;

	/** 统一登记攻击开始时的战斗状态。 */
	void NotifyAttackStarted();

	/** 统一登记攻击结束时的战斗状态。 */
	void NotifyAttackEnded();

	/** 若配置了 Montage，则通过 AbilityTask 播放并等待生命周期事件。 */
	bool PlayAttackMontage();

	/** 等待攻击完成动画通知事件。 */
	void StartAttackFinishedEventTask();

	/** 空中动作等待攻击段与下坠尾段的分界事件。 */
	void StartAerialDescentEventTask();

	/** 下落攻击 Montage 启动成功后，以当前双 Serial 立即锁入下坠。 */
	bool BeginImmediateAerialDescent();

	/** 落地后从循环下坠切换到收尾 Section；成功时继续持有动作直到完成通知。 */
	bool TryEnterLandingSection();

	/** 取消 Ability 时停止当前攻击 Montage，避免状态已切换但旧动画仍播放。 */
	void StopAttackMontage(float OverrideBlendOutTime = -1.0f) const;

	/** 启动自动结束任务。 */
	void StartAttackTimelineTasks(float AttackDuration);

	/** 自动结束 Ability 的回调。 */
	UFUNCTION()
	void HandleAttackFinished();

	/** 攻击完成动画通知回调。 */
	UFUNCTION()
	void HandleAttackFinishedEvent(FGameplayEventData Payload);

	UFUNCTION()
	void HandleAerialDescentEvent(FGameplayEventData Payload);

	void HandleAerialLanded(int32 AirborneCycleSerial, int32 ActionSerial);

	/** 所有异步动画/任务回调在改状态前都必须确认仍持有相同动作 Serial。 */
	bool IsRegisteredActionCurrent() const;

	/** Montage 播放到末尾但未收到攻击完成通知时只报错，不释放动作。 */
	UFUNCTION()
	void HandleAttackMontageCompleted();

	/** Montage 被覆盖/中断或 Task 被取消时统一取消 Ability（两种委托语义一致，共用一个处理器）。 */
	UFUNCTION()
	void HandleAttackMontageAborted();

	/** 蓝图层攻击开始回调。 */
	UFUNCTION(BlueprintImplementableEvent, Category = "ActionDemo|Attack", meta = (DisplayName = "On Attack Started"))
	void K2_OnAttackStarted();

	/** 蓝图层攻击结束回调。 */
	UFUNCTION(BlueprintImplementableEvent, Category = "ActionDemo|Attack", meta = (DisplayName = "On Attack Finished"))
	void K2_OnAttackFinished();

	/** 当前 Ability 生命周期内是否已登记战斗状态。 */
	bool bCombatStateRegistered = false;

	/** 当前 Ability 登记到 CombatComponent 后获得的动作实例编号。 */
	int32 RegisteredActionSerial = INDEX_NONE;

	/** 防止 Montage 时长和默认时长同时启动两个自动结束任务。 */
	bool bAttackFinishTaskStarted = false;

	/** 是否已收到攻击完成动画通知。 */
	bool bAttackFinishedReceived = false;

	/** 当前攻击 Montage 播放任务。 */
	UPROPERTY()
	TObjectPtr<UAbilityTask_PlayMontageAndWait> AttackMontageTask;

	/** 攻击完成事件等待任务。 */
	UPROPERTY()
	TObjectPtr<UAbilityTask_WaitGameplayEvent> AttackFinishedEventTask;

	UPROPERTY()
	TObjectPtr<UAbilityTask_WaitGameplayEvent> AerialDescentEventTask;

	int32 RegisteredAerialCycleSerial = INDEX_NONE;
	bool bHandlingAerialLanding = false;
	bool bLandingSectionStarted = false;
};
