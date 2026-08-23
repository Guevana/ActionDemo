#pragma once

#include "CoreMinimal.h"
#include "RuntimeData/IADRuntimeDataPage.h"
#include "Widgets/SCompoundWidget.h"

class SHorizontalBox;
class SWidgetSwitcher;
class UWorld;
class UAbilitySystemComponent;
template<typename OptionType>
class SComboBox;

struct FADRuntimeActorOption
{
	TWeakObjectPtr<AActor> Actor;
	FString Label;
};

/** 用于在 PIE 重建 Actor 后恢复上次选择，不能保存运行时 Actor 指针。 */
struct FADRuntimeActorSelectionKey
{
	FString ActorName;
	FString ClassPath;

	bool IsValid() const
	{
		return !ActorName.IsEmpty() && !ClassPath.IsEmpty();
	}

	void Reset()
	{
		ActorName.Reset();
		ClassPath.Reset();
	}
};

class SADRuntimeDataPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SADRuntimeDataPanel) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	using FActorOptionPtr = TSharedPtr<FADRuntimeActorOption>;

	EActiveTimerReturnType HandleRefreshTimer(double InCurrentTime, float InDeltaTime);
	void RefreshActorOptions();
	void RefreshActivePage();
	UWorld* FindRuntimeWorld() const;
	UAbilitySystemComponent* GetAbilitySystemComponent(const AActor* Actor) const;
	bool IsInspectableActor(const AActor* Actor) const;
	bool IsSelectedActorStillAvailable() const;
	FString BuildActorLabel(const AActor* Actor) const;
	FADRuntimeActorSelectionKey BuildSelectionKey(const AActor* Actor) const;
	bool MatchesRememberedActor(const AActor* Actor) const;
	void TryRestoreSelectedActor();

	TSharedRef<SWidget> BuildActorCombo();
	TSharedRef<SWidget> BuildNavigationBar();
	TSharedRef<SWidget> BuildPageSwitcher();
	TSharedRef<SWidget> GenerateActorComboRow(FActorOptionPtr Option) const;
	FText GetSelectedActorText() const;
	FText GetRuntimeWorldStatusText() const;
	void HandleActorSelectionChanged(FActorOptionPtr NewSelection, ESelectInfo::Type SelectInfo);
	void SelectPage(FName PageId);
	FReply HandlePageButtonClicked(FName PageId);

	TArray<FActorOptionPtr> ActorOptions;
	TSharedPtr<SComboBox<FActorOptionPtr>> ActorComboBox;
	TWeakObjectPtr<AActor> SelectedActor;
	FADRuntimeActorSelectionKey RememberedActor;

	TArray<TSharedRef<IADRuntimeDataPage>> Pages;
	FName ActivePageId;
	TSharedPtr<SWidgetSwitcher> PageSwitcher;
	TSharedPtr<SHorizontalBox> NavigationBar;
};
