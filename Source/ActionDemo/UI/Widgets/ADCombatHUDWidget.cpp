#include "UI/Widgets/ADCombatHUDWidget.h"

void UADCombatHUDWidget::SetViewModel(UADCombatUIViewModel* InViewModel)
{
	if (ViewModel != InViewModel)
	{
		UnbindViewModel();
		ViewModel = InViewModel;
	}
	if (bConstructed)
	{
		BindViewModel();
	}
}

void UADCombatHUDWidget::BindViewModel()
{
	if (ViewModel != nullptr)
	{
		ViewModel->OnAttributeStateChanged.AddUniqueDynamic(this, &UADCombatHUDWidget::HandleAttributeStateChanged);
		ViewModel->OnAbilityStateChanged.AddUniqueDynamic(this, &UADCombatHUDWidget::HandleAbilityStateChanged);
		ViewModel->OnFullSnapshotReady.AddUniqueDynamic(this, &UADCombatHUDWidget::HandleFullSnapshotReady);
		ViewModel->OnSnapshotCleared.AddUniqueDynamic(this, &UADCombatHUDWidget::HandleSnapshotCleared);
		ViewModel->OnInputObserved.AddUniqueDynamic(this, &UADCombatHUDWidget::HandleInputObserved);
		ViewModel->OnBufferedInputChanged.AddUniqueDynamic(this, &UADCombatHUDWidget::HandleBufferedInputChanged);
	}

	HandleFullSnapshotReady();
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

	// 蓝图 Construct 建立槽位映射后才派发初始值。移出再加入视口时也需要恢复订阅。
	bConstructed = true;
	BindViewModel();
}

void UADCombatHUDWidget::NativeDestruct()
{
	bConstructed = false;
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
	if (!ViewModel || !ViewModel->HasSnapshot())
	{
		OnCombatSnapshotCleared();
		return;
	}

	// 映射由 WBP 的 Construct 或 Ready 建立，初始值和增量一律经同一槽位接口呈现。
	const auto* Source = ViewModel.Get();
	const auto IsCurrent = [this, Source]() { return bConstructed && ViewModel == Source && Source->HasSnapshot(); };
	OnCombatSnapshotReady();
	if (!IsCurrent()) return;
	const auto Attributes = ViewModel->GetAttributeStates();
	const auto Abilities = ViewModel->GetAbilityStates();
	for (const auto& State : Attributes)
	{
		OnAttributeSlotChanged(State.ViewId, State);
		if (!IsCurrent()) return;
	}
	for (const auto& State : Abilities)
	{
		OnAbilitySlotChanged(State.ViewId, State);
		if (!IsCurrent()) return;
	}
	OnBufferedInputChanged(ViewModel->GetBufferedInputState());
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
}
