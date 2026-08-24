#include "UI/Widgets/ADCombatHUDWidget.h"

#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "UI/ADCombatUIViewModel.h"

void UADCombatHUDWidget::SetViewModel(UADCombatUIViewModel* InViewModel)
{
	if (ViewModel == InViewModel)
	{
		RebuildSummary();
		return;
	}

	UnbindViewModel();
	ViewModel = InViewModel;
	if (ViewModel != nullptr)
	{
		ViewModel->OnAttributeStateChanged.AddUniqueDynamic(this, &UADCombatHUDWidget::HandleAttributeStateChanged);
		ViewModel->OnAbilityStateChanged.AddUniqueDynamic(this, &UADCombatHUDWidget::HandleAbilityStateChanged);
		ViewModel->OnFullSnapshotReady.AddUniqueDynamic(this, &UADCombatHUDWidget::HandleFullSnapshotReady);
	}
	RebuildSummary();
}

void UADCombatHUDWidget::NativeDestruct()
{
	UnbindViewModel();
	Super::NativeDestruct();
}

void UADCombatHUDWidget::HandleAttributeStateChanged(FName ViewId, FADUIAttributeState State)
{
	RebuildSummary();
}

void UADCombatHUDWidget::HandleAbilityStateChanged(FName ViewId, FADUIAbilityState State)
{
	RebuildSummary();
}

void UADCombatHUDWidget::HandleFullSnapshotReady()
{
	RebuildSummary();
}

void UADCombatHUDWidget::UnbindViewModel()
{
	if (ViewModel != nullptr)
	{
		ViewModel->OnAttributeStateChanged.RemoveDynamic(this, &UADCombatHUDWidget::HandleAttributeStateChanged);
		ViewModel->OnAbilityStateChanged.RemoveDynamic(this, &UADCombatHUDWidget::HandleAbilityStateChanged);
		ViewModel->OnFullSnapshotReady.RemoveDynamic(this, &UADCombatHUDWidget::HandleFullSnapshotReady);
	}
	ViewModel = nullptr;
}

void UADCombatHUDWidget::RebuildSummary()
{
	if (SummaryList == nullptr)
	{
		return;
	}

	SummaryList->ClearChildren();
	if (ViewModel == nullptr)
	{
		UTextBlock* WaitingText = NewObject<UTextBlock>(SummaryList);
		WaitingText->SetText(NSLOCTEXT("ActionDemoUI", "MechanicsNotReady", "机制数据未就绪"));
		WaitingText->SetColorAndOpacity(FSlateColor(FLinearColor::Gray));
		SummaryList->AddChildToVerticalBox(WaitingText);
		return;
	}

	for (const FADUIAttributeState& State : ViewModel->GetAttributeStates())
	{
		UTextBlock* AttributeText = NewObject<UTextBlock>(SummaryList);
		AttributeText->SetText(FText::Format(
			NSLOCTEXT("ActionDemoUI", "AttributeSummary", "{0}: {1} / {2}"),
			State.DisplayName,
			FText::AsNumber(FMath::RoundToInt(State.CurrentValue)),
			FText::AsNumber(FMath::RoundToInt(State.MaxValue))));
		AttributeText->SetColorAndOpacity(FSlateColor(State.bIsValid ? FLinearColor::White : FLinearColor::Red));
		SummaryList->AddChildToVerticalBox(AttributeText);
	}

	for (const FADUIAbilityState& State : ViewModel->GetAbilityStates())
	{
		UTextBlock* AbilityText = NewObject<UTextBlock>(SummaryList);
		AbilityText->SetText(FText::Format(
			NSLOCTEXT("ActionDemoUI", "AbilitySummary", "{0}: {1}"),
			State.DisplayName,
			State.bMechanicallyAvailable
				? NSLOCTEXT("ActionDemoUI", "AbilityAvailable", "可用")
				: NSLOCTEXT("ActionDemoUI", "AbilityUnavailable", "不可用")));
		AbilityText->SetColorAndOpacity(FSlateColor(
			State.bMechanicallyAvailable ? FLinearColor(0.1f, 0.8f, 0.2f) : FLinearColor::Gray));
		SummaryList->AddChildToVerticalBox(AbilityText);
	}
}
