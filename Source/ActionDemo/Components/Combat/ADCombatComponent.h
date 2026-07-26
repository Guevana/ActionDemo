#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Components/Combat/ADCombatCancelTypes.h"
#include "Components/Combat/ADCombatHitTypes.h"
#include "GameplayTagContainer.h"
#include "UObject/ObjectKey.h"
#include "ADCombatComponent.generated.h"

class UAnimSequenceBase;
class UGameplayAbility;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FADCombatHitConfirmedSignature, const FADCombatHitEventData&, HitData);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FADComboWindowOpenedSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FADTaggedCancelWindowOpenedSignature, FGameplayTag, WindowTag);

/**
 * 战斗主控组件。
 * 维护动作上下文、取消窗口和命中事件入口，是 Ability 与表现层之间的协调点。
 */
UCLASS(ClassGroup=(ActionDemo), BlueprintType, Blueprintable, meta=(BlueprintSpawnableComponent))
class ACTIONDEMO_API UADCombatComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UADCombatComponent();

	/** 当前正在执行的动作标签。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Combat")
	FGameplayTag CurrentActionTag;

	/** 当前动作实例编号，用于识别旧 Ability / 旧 Notify 的过期回调。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Combat")
	int32 CurrentActionSerial = INDEX_NONE;

	/** 当前动作对应的 Ability 类，供调试和后续 StateTree 精确跟踪使用。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Combat")
	TSubclassOf<UGameplayAbility> CurrentActionAbilityClass;

	/** 当前动作开始时的世界时间。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Combat")
	float CurrentActionStartTime = -1.0f;

	/** 最近一次完成的动作标签，供 StateTree 判定连段跳转。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Combat")
	FGameplayTag LastCompletedActionTag;

	/** 最近一次完成的动作实例编号。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Combat")
	int32 LastCompletedActionSerial = INDEX_NONE;

	/** 最近一次完成动作对应的 Ability 类，供表现层清理残留 Montage。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Combat")
	TSubclassOf<UGameplayAbility> LastCompletedActionAbilityClass;

	/** 当前是否处于连段窗口。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Combat")
	bool bInComboWindow = false;

	/** 当前是否处于广义动作取消窗口。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Combat")
	bool bInActionCancelWindow = false;

	/** 当前激活的窗口标签。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Combat")
	FGameplayTagContainer ActiveCancelWindowTags;

	/** 标准命中确认事件，供表现层和蓝图监听。 */
	UPROPERTY(BlueprintAssignable, Category = "ActionDemo|Combat")
	FADCombatHitConfirmedSignature OnCombatHitConfirmed;

	/** 连段窗口从关闭切换到开启时广播，用于驱动连段预输入消费。 */
	UPROPERTY(BlueprintAssignable, Category = "ActionDemo|Combat")
	FADComboWindowOpenedSignature OnComboWindowOpened;

	/** 任意窗口从关闭切换到开启时广播，用于驱动 DirectAbility 预输入重试。 */
	UPROPERTY(BlueprintAssignable, Category = "ActionDemo|Combat")
	FADTaggedCancelWindowOpenedSignature OnTaggedCancelWindowOpened;

	/** 标记一个动作开始执行，并返回本次动作实例编号。 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Combat")
	int32 NotifyActionStartedWithContext(const FGameplayTag& ActionTag, TSubclassOf<UGameplayAbility> AbilityClass);

	/** 标记指定动作实例结束；若实例编号已过期，则忽略旧动作的结束通知。 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Combat")
	void NotifyActionEndedByContext(const FGameplayTag& ActionTag, int32 ActionSerial);

	/** 当前动作实例是否仍然匹配。 */
	UFUNCTION(BlueprintPure, Category = "ActionDemo|Combat")
	bool IsCurrentActionContext(const FGameplayTag& ActionTag, int32 ActionSerial) const;

	/** 由 AD Combo Window 动画通知状态驱动连段窗口开启；SourceAnimation 用于隔离不同 Montage 的窗口计数。 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Combat")
	void BeginComboWindowFromNotify(UAnimSequenceBase* SourceAnimation = nullptr);

	/** 由 AD Combo Window 动画通知状态驱动连段窗口关闭。 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Combat")
	void EndComboWindowFromNotify(UAnimSequenceBase* SourceAnimation = nullptr);

	/** 由 AD Action Cancel Window 动画通知状态驱动动作取消窗口开启。 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Combat")
	void BeginActionCancelWindowFromNotify(UAnimSequenceBase* SourceAnimation = nullptr);

	/** 由 AD Action Cancel Window 动画通知状态驱动动作取消窗口关闭。 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Combat")
	void EndActionCancelWindowFromNotify(UAnimSequenceBase* SourceAnimation = nullptr);

	/** 开启指定窗口。 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Combat")
	void BeginCancelWindowByTag(FGameplayTag WindowTag);

	/** 关闭指定窗口。 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Combat")
	void EndCancelWindowByTag(FGameplayTag WindowTag);

	/** 查询指定窗口是否处于开启状态。 */
	UFUNCTION(BlueprintPure, Category = "ActionDemo|Combat")
	bool IsCancelWindowActive(FGameplayTag WindowTag) const;

	/** 清空取消窗口状态。 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Combat")
	void ResetCancelWindowState();

	/** 清空当前动作、最近动作和取消窗口状态，用于死亡等强制中断场景。 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Combat")
	void ResetCombatState();

	/** 当前是否存在正在执行的动作。 */
	UFUNCTION(BlueprintPure, Category = "ActionDemo|Combat")
	bool HasActiveAction() const;

	/** 根据当前动作配置判断是否允许本次取消。 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Combat")
	FADCombatCancelDecision EvaluateCancelRequest(const FADCombatCancelRequest& Request) const;

	/** 设置下一次取消当前动作时使用的 Montage 淡出覆盖值。 */
	void SetPendingCancelBlendOutOverride(float BlendOutTime);

	/** 读取当前动作取消 Montage 淡出时间。 */
	float ResolveCancelMontageBlendOutTime(float DefaultBlendOutTime) const;

	/** 停止已经结束逻辑但仍在播放的动作 Montage；当前有动作占用时不会停止，避免打断正常攻击。 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Combat")
	bool StopResidualActionMontage();

	/** 命中检测统一入口。 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Combat")
	void HandleHitConfirmed(const FADCombatHitEventData& HitData);

	/** 根据当前动作 Ability 配置补全命中伤害效果。 */
	void FillHitDataFromCurrentAction(FADCombatHitEventData& HitData) const;

protected:
	void BeginCancelWindowInternal(FGameplayTag WindowTag, UAnimSequenceBase* SourceAnimation);

	void EndCancelWindowInternal(FGameplayTag WindowTag, UAnimSequenceBase* SourceAnimation);

	bool DoesCancelRuleMatchRequest(const FADCombatCancelRule& Rule, const FADCombatCancelRequest& Request) const;

	bool IsAnyCancelWindowActive() const;

	void RefreshWindowBooleans();

	/** 同步 Combat 状态到 ASC 标签。 */
	void SyncCancelWindowTag();

	/** 当取消窗口刚开启时广播一次。 */
	void BroadcastCancelWindowOpenedIfNeeded(FGameplayTag WindowTag, bool bWasWindowActive);

	/** 命中/极限闪避共用的 GameplayEvent 构造入口。 */
	FGameplayEventData BuildHitGameplayEventData(const FADCombatHitEventData& HitData, const FGameplayTag& EventTag, bool bIncludeDamageEffectClass) const;

	void SendHitGameplayEvent(const FADCombatHitEventData& HitData) const;

	bool TryHandlePerfectDodge(const FADCombatHitEventData& HitData) const;

	void SendPerfectDodgeGameplayEvent(const FADCombatHitEventData& HitData) const;

	/** 当前通知状态层级计数：按窗口标签 + 来源动画分别计数，重叠通知不会误关窗口，被打断旧 Montage 的迟到 NotifyEnd 也不会误减当前动作的窗口计数。 */
	TMap<FGameplayTag, TMap<TObjectKey<UAnimSequenceBase>, int32>> CancelWindowNotifyCounts;

	/** 下一次取消当前动作时使用的 Montage 淡出覆盖值。 */
	float PendingCancelBlendOutOverride = -1.0f;

	/** 动作实例编号生成器，只在动作开始时递增。 */
	int32 NextActionSerial = 0;
};
