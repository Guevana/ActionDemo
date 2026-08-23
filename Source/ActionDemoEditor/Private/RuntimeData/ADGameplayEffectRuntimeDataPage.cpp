#include "RuntimeData/ADGameplayEffectRuntimeDataPage.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "GameplayEffect.h"
#include "GameplayEffectTypes.h"
#include "Styling/AppStyle.h"
#include "Widgets/Input/SSearchBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SSeparator.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Views/SHeaderRow.h"
#include "Widgets/Views/STableRow.h"

#define LOCTEXT_NAMESPACE "FADGameplayEffectRuntimeDataPage"

namespace
{
	class SADGameplayEffectRuntimeRowWidget : public SMultiColumnTableRow<TSharedPtr<FADGameplayEffectRuntimeRow>>
	{
	public:
		SLATE_BEGIN_ARGS(SADGameplayEffectRuntimeRowWidget) {}
			SLATE_ARGUMENT(TSharedPtr<FADGameplayEffectRuntimeRow>, Row)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs, const TSharedRef<STableViewBase>& OwnerTable)
		{
			Row = InArgs._Row;
			SMultiColumnTableRow<TSharedPtr<FADGameplayEffectRuntimeRow>>::Construct(
				FSuperRowType::FArguments().Padding(FMargin(4.0f, 2.0f)),
				OwnerTable);
		}

		virtual TSharedRef<SWidget> GenerateWidgetForColumn(const FName& ColumnName) override
		{
			FText Text = FText::GetEmpty();
			if (Row.IsValid())
			{
				if (ColumnName == TEXT("Effect"))
				{
					Text = FText::FromString(Row->EffectName);
				}
				else if (ColumnName == TEXT("Stacks"))
				{
					Text = FText::AsNumber(Row->StackCount);
				}
				else if (ColumnName == TEXT("Level"))
				{
					Text = FText::AsNumber(Row->Level);
				}
				else if (ColumnName == TEXT("Duration"))
				{
					Text = FText::FromString(Row->DurationText);
				}
				else if (ColumnName == TEXT("GrantedTags"))
				{
					Text = FText::FromString(Row->GrantedTags);
				}
			}

			return SNew(STextBlock)
				.Text(Text)
				.Font(FAppStyle::GetFontStyle("PropertyWindow.NormalFont"));
		}

	private:
		TSharedPtr<FADGameplayEffectRuntimeRow> Row;
	};
}

bool FADGameplayEffectRuntimeRow::MatchesFilter(const FString& InFilterText) const
{
	return InFilterText.IsEmpty()
		|| EffectName.Contains(InFilterText, ESearchCase::IgnoreCase)
		|| GrantedTags.Contains(InFilterText, ESearchCase::IgnoreCase)
		|| DurationText.Contains(InFilterText, ESearchCase::IgnoreCase);
}

FName FADGameplayEffectRuntimeDataPage::GetId() const
{
	return TEXT("GameplayEffect");
}

FText FADGameplayEffectRuntimeDataPage::GetDisplayName() const
{
	return LOCTEXT("GameplayEffectPageTitle", "GameplayEffect");
}

bool FADGameplayEffectRuntimeDataPage::SupportsActor(const AActor* Actor) const
{
	return GetAbilitySystemComponent(Actor) != nullptr;
}

TSharedRef<SWidget> FADGameplayEffectRuntimeDataPage::BuildWidget()
{
	StatusText = LOCTEXT("GameplayEffectWaitingForActor", "Select a PIE/SIE actor with an Ability System Component.");

	return SNew(SBorder)
		.BorderImage(FAppStyle::GetBrush("Brushes.Panel"))
		.Padding(8.0f)
		[
			SNew(SVerticalBox)

			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(SSearchBox)
				.HintText(LOCTEXT("GameplayEffectSearchHint", "Search gameplay effects or granted tags"))
				.OnTextChanged_Raw(this, &FADGameplayEffectRuntimeDataPage::HandleSearchTextChanged)
			]

			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0.0f, 8.0f, 0.0f, 6.0f)
			[
				SNew(STextBlock)
				.Text_Lambda([this]() { return GetStatusText(); })
				.Font(FAppStyle::GetFontStyle("PropertyWindow.NormalFont"))
			]

			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(SSeparator)
			]

			+ SVerticalBox::Slot()
			.FillHeight(1.0f)
			.Padding(0.0f, 6.0f, 0.0f, 0.0f)
			[
				SAssignNew(ListView, SListView<FRowPtr>)
				.ListItemsSource(&FilteredRows)
				.SelectionMode(ESelectionMode::None)
				.OnGenerateRow_Raw(this, &FADGameplayEffectRuntimeDataPage::GenerateRow)
				.HeaderRow
				(
					SNew(SHeaderRow)
					+ SHeaderRow::Column(TEXT("Effect"))
					.DefaultLabel(LOCTEXT("EffectColumn", "Effect"))
					.FillWidth(0.28f)
					+ SHeaderRow::Column(TEXT("Stacks"))
					.DefaultLabel(LOCTEXT("StacksColumn", "Stacks"))
					.FillWidth(0.10f)
					+ SHeaderRow::Column(TEXT("Level"))
					.DefaultLabel(LOCTEXT("LevelColumn", "Level"))
					.FillWidth(0.10f)
					+ SHeaderRow::Column(TEXT("Duration"))
					.DefaultLabel(LOCTEXT("DurationColumn", "Remaining / Total"))
					.FillWidth(0.20f)
					+ SHeaderRow::Column(TEXT("GrantedTags"))
					.DefaultLabel(LOCTEXT("GrantedTagsColumn", "Granted Tags"))
					.FillWidth(0.32f)
				)
			]
		];
}

void FADGameplayEffectRuntimeDataPage::Refresh(const TWeakObjectPtr<AActor>& SelectedActor)
{
	AllRows.Reset();

	AActor* Actor = SelectedActor.Get();
	if (!IsValid(Actor))
	{
		StatusText = LOCTEXT("GameplayEffectNoActor", "Select a PIE/SIE actor with an Ability System Component.");
		RebuildFilteredRows();
		return;
	}

	UAbilitySystemComponent* AbilitySystemComponent = GetAbilitySystemComponent(Actor);
	if (AbilitySystemComponent == nullptr)
	{
		StatusText = LOCTEXT("GameplayEffectNoASC", "Selected actor does not have a valid Ability System Component.");
		RebuildFilteredRows();
		return;
	}

	const float WorldTime = Actor->GetWorld() != nullptr ? Actor->GetWorld()->GetTimeSeconds() : 0.0f;
	const FGameplayEffectQuery Query;
	for (const FActiveGameplayEffectHandle& Handle : AbilitySystemComponent->GetActiveEffects(Query))
	{
		const FActiveGameplayEffect* ActiveEffect = AbilitySystemComponent->GetActiveGameplayEffect(Handle);
		if (ActiveEffect == nullptr || ActiveEffect->Spec.Def == nullptr)
		{
			continue;
		}

		FRowPtr Row = MakeShared<FADGameplayEffectRuntimeRow>();
		Row->EffectName = GetEffectDisplayName(ActiveEffect->Spec.Def);
		Row->StackCount = ActiveEffect->Spec.GetStackCount();
		Row->Level = ActiveEffect->Spec.GetLevel();
		Row->DurationText = GetDurationText(*ActiveEffect, WorldTime);

		FGameplayTagContainer GrantedTags;
		ActiveEffect->Spec.GetAllGrantedTags(GrantedTags);
		Row->GrantedTags = GrantedTags.ToStringSimple();
		AllRows.Add(Row);
	}

	AllRows.Sort([](const FRowPtr& Left, const FRowPtr& Right)
	{
		return Left.IsValid() && Right.IsValid() && Left->EffectName < Right->EffectName;
	});

	StatusText = FText::Format(
		LOCTEXT("GameplayEffectRowCount", "{0} active gameplay effects from {1}"),
		FText::AsNumber(AllRows.Num()),
		FText::FromString(Actor->GetActorNameOrLabel()));

	RebuildFilteredRows();
}

UAbilitySystemComponent* FADGameplayEffectRuntimeDataPage::GetAbilitySystemComponent(const AActor* Actor) const
{
	if (Actor == nullptr)
	{
		return nullptr;
	}

	if (const IAbilitySystemInterface* AbilityActor = Cast<IAbilitySystemInterface>(Actor))
	{
		return AbilityActor->GetAbilitySystemComponent();
	}

	return nullptr;
}

FString FADGameplayEffectRuntimeDataPage::GetEffectDisplayName(const UGameplayEffect* Effect) const
{
	if (Effect == nullptr)
	{
		return TEXT("None");
	}

	FString EffectName = Effect->GetClass()->GetName();
	EffectName.RemoveFromEnd(TEXT("_C"));
	return EffectName;
}

FString FADGameplayEffectRuntimeDataPage::GetDurationText(const FActiveGameplayEffect& ActiveEffect, float WorldTime) const
{
	const float Duration = ActiveEffect.GetDuration();
	if (Duration == FGameplayEffectConstants::INFINITE_DURATION)
	{
		return TEXT("Infinite");
	}

	return FString::Printf(TEXT("%.1fs / %.1fs"), FMath::Max(0.0f, ActiveEffect.GetTimeRemaining(WorldTime)), Duration);
}

void FADGameplayEffectRuntimeDataPage::RebuildFilteredRows()
{
	FilteredRows.Reset();
	for (const FRowPtr& Row : AllRows)
	{
		if (Row.IsValid() && Row->MatchesFilter(FilterText))
		{
			FilteredRows.Add(Row);
		}
	}

	if (ListView.IsValid())
	{
		ListView->RequestListRefresh();
	}
}

void FADGameplayEffectRuntimeDataPage::HandleSearchTextChanged(const FText& NewText)
{
	FilterText = NewText.ToString();
	RebuildFilteredRows();
}

FText FADGameplayEffectRuntimeDataPage::GetStatusText() const
{
	if (!FilterText.IsEmpty())
	{
		return FText::Format(
			LOCTEXT("GameplayEffectFilteredStatus", "{0} / {1} active gameplay effects"),
			FText::AsNumber(FilteredRows.Num()),
			FText::AsNumber(AllRows.Num()));
	}

	return StatusText;
}

TSharedRef<ITableRow> FADGameplayEffectRuntimeDataPage::GenerateRow(FRowPtr Row, const TSharedRef<STableViewBase>& OwnerTable) const
{
	return SNew(SADGameplayEffectRuntimeRowWidget, OwnerTable)
		.Row(Row);
}

#undef LOCTEXT_NAMESPACE
