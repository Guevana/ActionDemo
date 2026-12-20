#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Components/Combat/ADCombatCancelTypes.h"
#include "Components/Combat/ADCombatAbilityExecutionTypes.h"
#include "Components/Combat/ADCombatHitTypes.h"
#include "GameplayTagContainer.h"
#include "UObject/ObjectKey.h"
#include "ADCombatComponent.generated.h"

class UAnimSequenceBase;
class UGameplayAbility;
class AADCharacterBase;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FADCombatHitConfirmedSignature, const FADCombatHitEventData&, HitData);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FADComboWindowOpenedSignature);
DECLARE_MULTICAST_DELEGATE_TwoParams(FADCombatActionEndedNativeSignature, FGameplayTag, int32);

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

	/** 当前动作上下文被正常结束或强制重置时广播；持续表现据此同步清理。 */
	FADCombatActionEndedNativeSignature OnCombatActionEnded;

	/** 标准命中确认事件，供表现层和蓝图监听。 */
	UPROPERTY(BlueprintAssignable, Category = "ActionDemo|Combat")
	FADCombatHitConfirmedSignature OnCombatHitConfirmed;

	/** 连段窗口从关闭切换到开启时广播，用于驱动连段预输入消费。 */
	UPROPERTY(BlueprintAssignable, Category = "ActionDemo|Combat")
	FADComboWindowOpenedSignature OnComboWindowOpened;

	/** 标记一个动作开始执行，并返回本次动作实例编号。 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Combat")
	int32 NotifyActionStartedWithContext(
		const FGameplayTag& ActionTag,
		TSubclassOf<UGameplayAbility> AbilityClass,
		AADCharacterBase* AttackTargetCharacter = nullptr);

	/** 标记指定动作实例结束；若实例编号已过期，则忽略旧动作的结束通知。 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Combat")
	void NotifyActionEndedByContext(const FGameplayTag& ActionTag, int32 ActionSerial);

	/** 当前动作实例是否仍然匹配。 */
	UFUNCTION(BlueprintPure, Category = "ActionDemo|Combat")
	bool IsCurrentActionContext(const FGameplayTag& ActionTag, int32 ActionSerial) const;

	/** 返回当前动作实例冻结的攻击目标；它不等同于镜头锁定目标。 */
	AADCharacterBase* GetCurrentActionTargetCharacter() const;

	void SetCurrentActionTarget(int32 Serial, AADCharacterBase* Target);

	/** 读取当前帧的战斗事实；StateTree、命中检测和表现层必须经此接口读取。 */
	UFUNCTION(BlueprintPure, Category = "ActionDemo|Combat")
	FADCombatSnapshot GetCombatSnapshot() const;

	/** 在执行边界激活指定动作；StateTree 只提出意图，不拥有输入缓冲。 */
	bool TryExecuteCombatAbility(const FGameplayTag& ActionTag, const FGameplayTag& SourceInputTag = FGameplayTag(), bool bHighPriorityCancelInput = false);

	/** 带完整拒绝原因的执行入口，供 StateTree 调试任务使用。 */
	FADCombatAbilityExecutionResult TryExecuteCombatAbilityDetailed(
		const FGameplayTag& ActionTag,
		const FGameplayTag& SourceInputTag = FGameplayTag(),
		bool bHighPriorityCancelInput = false);

	/** 动作通知只接受本次攻击配置的 Montage。播放实例身份在通知入口校验。 */
	bool IsCurrentActionAnimation(const UAnimSequenceBase* Animation) const;

	/** 攻击完成通知可能落在自然淡出期，此时 AnimInstance 的 Active 表已移除该实例。 */
	void RegisterActionMontageInstance(int32 ActionSerial, int32 MontageInstanceID);
	bool IsCurrentActionPlayback(const UAnimSequenceBase* Animation, int32 MontageInstanceID) const;

	/** 由 AD Combo Window 动画通知状态驱动连段窗口开启。 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Combat")
	void BeginComboWindowFromNotify(UAnimSequenceBase* SourceAnimation, int32 NotifyInstanceId);

	/** 由 AD Combo Window 动画通知状态驱动连段窗口关闭。 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Combat")
	void EndComboWindowFromNotify(UAnimSequenceBase* SourceAnimation, int32 NotifyInstanceId);

	/** 由 AD Action Cancel Window 动画通知状态驱动动作取消窗口开启。 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Combat")
	void BeginActionCancelWindowFromNotify(UAnimSequenceBase* SourceAnimation, int32 NotifyInstanceId);

	/** 由 AD Action Cancel Window 动画通知状态驱动动作取消窗口关闭。 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Combat")
	void EndActionCancelWindowFromNotify(UAnimSequenceBase* SourceAnimation, int32 NotifyInstanceId);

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

	/** 在命中窗口开启时冻结当前动作的命中来源事实。 */
	bool CaptureHitSourceContext(const FGameplayTag& HitEventTag, FADHitSourceContext& OutContext) const;

	/** 兼容同步调用方：根据当前动作补全事件；异步命中必须改用 CaptureHitSourceContext。 */
	void FillHitDataFromCurrentAction(FADCombatHitEventData& HitData) const;

protected:
	void ClearCurrentAction();

	void BeginCancelWindowFromNotifyInternal(FGameplayTag WindowTag, UAnimSequenceBase* SourceAnimation, int32 NotifyInstanceId);

	void EndCancelWindowFromNotifyInternal(FGameplayTag WindowTag, UAnimSequenceBase* SourceAnimation, int32 NotifyInstanceId);

	/** 合并通知和手工来源，仅在开关变化时同步本组件拥有的一份 ASC 标签。 */
	void RefreshCancelWindow(FGameplayTag WindowTag);

	/** 命中/极限闪避共用的 GameplayEvent 构造入口。 */
	FGameplayEventData BuildHitGameplayEventData(const FADCombatHitEventData& HitData, const FGameplayTag& EventTag, bool bIncludeDamageEffectClass) const;

	void SendHitGameplayEvent(const FADCombatHitEventData& HitData) const;

	struct FCancelWindowNotifyInstance
	{
		int32 ActionSerial = INDEX_NONE;
		TObjectKey<UAnimSequenceBase> SourceAnimation;
	};

	/** NotifyInstanceId 是运行时唯一身份；ActionSerial 与动画只用于来源校验和诊断。 */
	TMap<FGameplayTag, TMap<int32, FCancelWindowNotifyInstance>> CancelWindowNotifyInstances;

	/** 非动画调用方的窗口引用计数，与 Notify 实例完全隔离。 */
	TMap<FGameplayTag, int32> ManualCancelWindowCounts;

	/** 下一次取消当前动作时使用的 Montage 淡出覆盖值。 */
	float PendingCancelBlendOutOverride = -1.0f;

	/** 动作实例编号生成器，只在动作开始时递增。 */
	int32 NextActionSerial = 0;

	/** 下列字段只由 CombatComponent 写入；外部消费者统一读取 FADCombatSnapshot。 */
	FGameplayTag CurrentActionTag;
	int32 CurrentActionSerial = INDEX_NONE;
	int32 CurrentMontageInstanceID = INDEX_NONE;
	UPROPERTY(Transient)
	TSubclassOf<UGameplayAbility> CurrentActionAbilityClass;
	/** 当前攻击实例冻结的攻击目标；独立于 TargetingComponent 的镜头锁定目标。 */
	TWeakObjectPtr<AADCharacterBase> CurrentActionTargetCharacter;
	double CurrentActionStartTime = -1.0;
	FGameplayTag LastCompletedActionTag;
	int32 LastCompletedActionSerial = INDEX_NONE;
	UPROPERTY(Transient)
	TSubclassOf<UGameplayAbility> LastCompletedActionAbilityClass;
	FGameplayTagContainer ActiveCancelWindowTags;
};
