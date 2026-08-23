#pragma once

#include "IADRuntimeDataPage.h"

#include "Widgets/Views/SListView.h"

class AActor;
class UAbilitySystemComponent;
class UGameplayEffect;
struct FActiveGameplayEffect;

struct FADGameplayEffectRuntimeRow
{
	FString EffectName;
	FString GrantedTags;
	FString DurationText;
	float Level = 0.0f;
	int32 StackCount = 0;

	bool MatchesFilter(const FString& InFilterText) const;
};

class FADGameplayEffectRuntimeDataPage : public IADRuntimeDataPage
{
public:
	virtual FName GetId() const override;
	virtual FText GetDisplayName() const override;
	virtual bool SupportsActor(const AActor* Actor) const override;
	virtual TSharedRef<SWidget> BuildWidget() override;
	virtual void Refresh(const TWeakObjectPtr<AActor>& SelectedActor) override;

private:
	using FRowPtr = TSharedPtr<FADGameplayEffectRuntimeRow>;

	UAbilitySystemComponent* GetAbilitySystemComponent(const AActor* Actor) const;
	FString GetEffectDisplayName(const UGameplayEffect* Effect) const;
	FString GetDurationText(const FActiveGameplayEffect& ActiveEffect, float WorldTime) const;
	void RebuildFilteredRows();
	void HandleSearchTextChanged(const FText& NewText);
	FText GetStatusText() const;
	TSharedRef<ITableRow> GenerateRow(FRowPtr Row, const TSharedRef<STableViewBase>& OwnerTable) const;

	TArray<FRowPtr> AllRows;
	TArray<FRowPtr> FilteredRows;
	TSharedPtr<SListView<FRowPtr>> ListView;
	FString FilterText;
	FText StatusText;
};
