#include "UI/Widgets/ADCombatHUDWidget.h"

void UADCombatHUDWidget::SetViewModel(UADCombatUIViewModel* InViewModel)
{
	if (ViewModel == InViewModel)
	{
		// 同一 ViewModel 可能对应重建过的 WBP 实例状态，重新通知一次全量快照。
		OnCombatSnapshotReady();
		return;
	}

	UnbindViewModel();
	ViewModel = InViewModel;
	if (ViewModel != nullptr)
	{
		ViewModel->OnAttributeStateChanged.AddUniqueDynamic(this, &UADCombatHUDWidget::HandleAttributeStateChanged);
		ViewModel->OnAbilityStateChanged.AddUniqueDynamic(this, &UADCombatHUDWidget::HandleAbilityStateChanged);
		ViewModel->OnFullSnapshotReady.AddUniqueDynamic(this, &UADCombatHUDWidget::HandleFullSnapshotReady);
		ViewModel->OnSnapshotCleared.AddUniqueDynamic(this, &UADCombatHUDWidget::HandleSnapshotCleared);
		ViewModel->OnInputObserved.AddUniqueDynamic(this, &UADCombatHUDWidget::HandleInputObserved);
		ViewModel->OnBufferedInputChanged.AddUniqueDynamic(this, &UADCombatHUDWidget::HandleBufferedInputChanged);
	}

	if (ViewModel != nullptr)
	{
		OnCombatSnapshotReady();
	}
	else
	{
		OnCombatSnapshotCleared();
	}
}

bool UADCombatHUDWidget::FindAttributeState(const FName ViewId, FADUIAttributeState& OutState) const
{
	if (ViewModel == nullptr)
	{
		return false;
	}

	for (const FADUIAttributeState& State : ViewModel->GetAttributeStates())
	{
		if (State.ViewId == ViewId)
		{
			OutState = State;
			return true;
		}
	}
	return false;
}

bool UADCombatHUDWidget::FindAbilityState(const FName ViewId, FADUIAbilityState& OutState) const
{
	if (ViewModel == nullptr)
	{
		return false;
	}

	for (const FADUIAbilityState& State : ViewModel->GetAbilityStates())
	{
		if (State.ViewId == ViewId)
		{
			OutState = State;
			return true;
		}
	}
	return false;
}

void UADCombatHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// PlayerController 在 CreateWidget 之后立刻 SetViewModel，早于本控件的 Construct，
	// 蓝图此时还没建立槽位映射。Super::NativeConstruct() 已经跑完蓝图的 Construct 事件，
	// 所以这里重发一次快照，保证首次绑定也能完整初始化。
	if (ViewModel != nullptr)
	{
		OnCombatSnapshotReady();
	}
	else
	{
		OnCombatSnapshotCleared();
	}
}

void UADCombatHUDWidget::NativeDestruct()
{
	UnbindViewModel();
	Super::NativeDestruct();
}

void UADCombatHUDWidget::HandleAttributeStateChanged(FName ViewId, FADUIAttributeState State)
{
	OnAttributeSlotChanged(ViewId, State);
}

void UADCombatHUDWidget::HandleAbilityStateChanged(FName ViewId, FADUIAbilityState State)
{
	OnAbilitySlotChanged(ViewId, State);
}

void UADCombatHUDWidget::HandleFullSnapshotReady()
{
	OnCombatSnapshotReady();
}

void UADCombatHUDWidget::HandleSnapshotCleared()
{
	OnCombatSnapshotCleared();
}

void UADCombatHUDWidget::HandleInputObserved(FADUIInputObservation Observation)
{
	OnInputObserved(Observation);
}

void UADCombatHUDWidget::HandleBufferedInputChanged(FADUIBufferedInputState State)
{
	OnBufferedInputChanged(State);
}

void UADCombatHUDWidget::UnbindViewModel()
{
	if (ViewModel != nullptr)
	{
		ViewModel->OnAttributeStateChanged.RemoveDynamic(this, &UADCombatHUDWidget::HandleAttributeStateChanged);
		ViewModel->OnAbilityStateChanged.RemoveDynamic(this, &UADCombatHUDWidget::HandleAbilityStateChanged);
		ViewModel->OnFullSnapshotReady.RemoveDynamic(this, &UADCombatHUDWidget::HandleFullSnapshotReady);
		ViewModel->OnSnapshotCleared.RemoveDynamic(this, &UADCombatHUDWidget::HandleSnapshotCleared);
		ViewModel->OnInputObserved.RemoveDynamic(this, &UADCombatHUDWidget::HandleInputObserved);
		ViewModel->OnBufferedInputChanged.RemoveDynamic(this, &UADCombatHUDWidget::HandleBufferedInputChanged);
	}
	ViewModel = nullptr;
}
