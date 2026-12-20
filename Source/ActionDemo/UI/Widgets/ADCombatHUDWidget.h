#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/ADCombatUIViewModel.h"
#include "ADCombatHUDWidget.generated.h"

/**
 * 战斗 HUD 的只读数据泵：订阅 ViewModel 并把快照转发给蓝图。
 * 不创建控件、不持有布局、不决定 ViewId 的呈现顺序；槽位映射与全部表现由 WBP 负责。
 */
UCLASS(Abstract, Blueprintable)
class ACTIONDEMO_API UADCombatHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 由 PlayerController 在创建后调用；传入同一 ViewModel 时只重新通知快照。 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|UI")
	void SetViewModel(UADCombatUIViewModel* InViewModel);

	/** 蓝图自行遍历快照时使用；未绑定时返回空数组。 */
	UFUNCTION(BlueprintPure, Category = "ActionDemo|UI")
	UADCombatUIViewModel* GetCombatViewModel() const { return ViewModel; }

	/** 按 ViewId 查询单条快照，供槽位驱动的刷新路径使用。 */
	UFUNCTION(BlueprintPure, Category = "ActionDemo|UI")
	bool FindAttributeState(FName ViewId, FADUIAttributeState& OutState) const;

	UFUNCTION(BlueprintPure, Category = "ActionDemo|UI")
	bool FindAbilityState(FName ViewId, FADUIAbilityState& OutState) const;

protected:
	/** 蓝图 Construct 事件在 Super::NativeConstruct() 内触发，重发快照必须排在其后。 */
	virtual void NativeConstruct() override;

	virtual void NativeDestruct() override;

	/** 全量快照就绪：蓝图在此建立 ViewId 到槽位的映射并初始化显示。 */
	UFUNCTION(BlueprintImplementableEvent, Category = "ActionDemo|UI", meta = (DisplayName = "On Combat Snapshot Ready"))
	void OnCombatSnapshotReady();

	/** 单条资源变化：蓝图只更新对应槽位，避免打断条状动画。 */
	UFUNCTION(BlueprintImplementableEvent, Category = "ActionDemo|UI", meta = (DisplayName = "On Attribute Slot Changed"))
	void OnAttributeSlotChanged(FName ViewId, const FADUIAttributeState& State);

	/** 单条机制资格变化：`State.FailureStage` 可区分未授予、条件不满足与资源不足。 */
	UFUNCTION(BlueprintImplementableEvent, Category = "ActionDemo|UI", meta = (DisplayName = "On Ability Slot Changed"))
	void OnAbilitySlotChanged(FName ViewId, const FADUIAbilityState& State);

	/** 解绑或机制数据未就绪：蓝图必须清空或隐藏 HUD，否则会保留上一个角色的数值。 */
	UFUNCTION(BlueprintImplementableEvent, Category = "ActionDemo|UI", meta = (DisplayName = "On Combat Snapshot Cleared"))
	void OnCombatSnapshotCleared();

	/**
	 * 一次战斗输入被分发：蓝图按 InputTag 给出按下反馈。
	 * `Observation.bAccepted` 只表示分发被接受，不承诺动作执行完成。
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "ActionDemo|UI", meta = (DisplayName = "On Input Observed"))
	void OnInputObserved(const FADUIInputObservation& Observation);

	/** 预输入槽位变化：入队、被消费、过期、清空都会触发。 */
	UFUNCTION(BlueprintImplementableEvent, Category = "ActionDemo|UI", meta = (DisplayName = "On Buffered Input Changed"))
	void OnBufferedInputChanged(const FADUIBufferedInputState& State);

private:
	UFUNCTION()
	void HandleAttributeStateChanged(FName ViewId, FADUIAttributeState State);

	UFUNCTION()
	void HandleAbilityStateChanged(FName ViewId, FADUIAbilityState State);

	UFUNCTION()
	void HandleFullSnapshotReady();

	UFUNCTION()
	void HandleSnapshotCleared();

	UFUNCTION()
	void HandleInputObserved(FADUIInputObservation Observation);

	UFUNCTION()
	void HandleBufferedInputChanged(FADUIBufferedInputState State);

	void BindViewModel();
	void UnbindViewModel();

	bool bConstructed = false;

	UPROPERTY(Transient)
	TObjectPtr<UADCombatUIViewModel> ViewModel;
};
