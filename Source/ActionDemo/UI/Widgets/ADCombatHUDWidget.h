#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/ADCombatUIViewModel.h"
#include "ADCombatHUDWidget.generated.h"

class UVerticalBox;

/** 最小战斗机制 HUD；只消费 ViewModel 快照，不直接访问 GAS。 */
UCLASS(Abstract, Blueprintable)
class ACTIONDEMO_API UADCombatHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|UI")
	void SetViewModel(UADCombatUIViewModel* InViewModel);

protected:
	virtual void NativeDestruct() override;

	/** 蓝图中的行容器；C++ 按配置顺序重建最小文本视图。 */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget))
	TObjectPtr<UVerticalBox> SummaryList;

private:
	UFUNCTION()
	void HandleAttributeStateChanged(FName ViewId, FADUIAttributeState State);

	UFUNCTION()
	void HandleAbilityStateChanged(FName ViewId, FADUIAbilityState State);

	UFUNCTION()
	void HandleFullSnapshotReady();

	void UnbindViewModel();
	void RebuildSummary();

	UPROPERTY(Transient)
	TObjectPtr<UADCombatUIViewModel> ViewModel;
};
