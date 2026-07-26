#include "Validation/ADCombatAssetValidators.h"

#include "AbilitySystem/Data/ADCombatActionData.h"
#include "Animation/AnimMontage.h"
#include "Animation/Notifies/ADAnimNotify_AttackFinished.h"
#include "AnimNotifyState_MotionWarping.h"
#include "Character/Enemy/ADEnemyConfigData.h"
#include "Input/Data/ADInputConfigData.h"
#include "RootMotionModifier.h"

#define LOCTEXT_NAMESPACE "ADCombatAssetValidators"

// ---------------------------------------------------------------------------
// UADAssetValidator_CombatAction
// ---------------------------------------------------------------------------

bool UADAssetValidator_CombatAction::CanValidateAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& InContext) const
{
	return Cast<UADCombatActionData>(InAsset) != nullptr;
}

EDataValidationResult UADAssetValidator_CombatAction::ValidateLoadedAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& Context)
{
	const UADCombatActionData* ActionData = CastChecked<UADCombatActionData>(InAsset);
	bool bAnyError = false;

	if (ActionData->AttackMontage != nullptr && ActionData->bAutoPlayMontage)
	{
		bool bHasAttackFinishedNotify = false;
		for (const FAnimNotifyEvent& NotifyEvent : ActionData->AttackMontage->Notifies)
		{
			if (Cast<UADAnimNotify_AttackFinished>(NotifyEvent.Notify) != nullptr)
			{
				bHasAttackFinishedNotify = true;
				break;
			}
		}

		if (!bHasAttackFinishedNotify)
		{
			bAnyError = true;
			AssetFails(InAsset, FText::Format(
				LOCTEXT("MissingAttackFinished", "攻击 Montage {0} 缺少 AD Attack Finished 通知：攻击 Ability 将永久占用动作所有权，直到被取消。"),
				FText::FromString(GetNameSafe(ActionData->AttackMontage))));
		}

		if (ActionData->bUpdateLockOnWarpTargetOnCommit && !ActionData->LockOnWarpTargetName.IsNone())
		{
			for (const FAnimNotifyEvent& NotifyEvent : ActionData->AttackMontage->Notifies)
			{
				const UAnimNotifyState_MotionWarping* WarpNotify = Cast<UAnimNotifyState_MotionWarping>(NotifyEvent.NotifyStateClass);
				const URootMotionModifier_Warp* WarpModifier = WarpNotify != nullptr ? Cast<URootMotionModifier_Warp>(WarpNotify->RootMotionModifier) : nullptr;
				if (WarpModifier != nullptr)
				{
					const FName NotifyWarpTargetName = WarpModifier->WarpTargetName;
					if (!NotifyWarpTargetName.IsNone() && NotifyWarpTargetName != ActionData->LockOnWarpTargetName)
					{
						AssetWarning(InAsset, FText::Format(
							LOCTEXT("WarpTargetMismatch", "Motion Warping Notify 的 Warp Target 名 {0} 与 ActionData 配置 {1} 不一致，锁定修正不会生效。"),
							FText::FromName(NotifyWarpTargetName),
							FText::FromName(ActionData->LockOnWarpTargetName)));
					}
				}
			}
		}
	}

	if (ActionData->CancelRules.IsEmpty())
	{
		AssetWarning(InAsset, LOCTEXT("NoCancelRules", "未配置任何取消规则：该动作期间闪避/技能/连段输入都会被拒绝。若是有意为之可忽略。"));
	}

	for (int32 RuleIndex = 0; RuleIndex < ActionData->CancelRules.Num(); ++RuleIndex)
	{
		const FADCombatCancelRule& Rule = ActionData->CancelRules[RuleIndex];
		if (!Rule.InputTag.IsValid() && !Rule.TargetAbilityTag.IsValid() && Rule.TargetAbilityClass == nullptr)
		{
			bAnyError = true;
			AssetFails(InAsset, FText::Format(
				LOCTEXT("EmptyCancelRule", "取消规则 #{0} 没有任何匹配字段（InputTag/TargetAbilityTag/TargetAbilityClass），运行时会静默不匹配。"),
				FText::AsNumber(RuleIndex)));
		}
	}

	if (!bAnyError)
	{
		AssetPasses(InAsset);
	}

	return bAnyError ? EDataValidationResult::Invalid : EDataValidationResult::Valid;
}

// ---------------------------------------------------------------------------
// UADAssetValidator_InputConfig
// ---------------------------------------------------------------------------

bool UADAssetValidator_InputConfig::CanValidateAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& InContext) const
{
	return Cast<UADInputConfigData>(InAsset) != nullptr;
}

EDataValidationResult UADAssetValidator_InputConfig::ValidateLoadedAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& Context)
{
	const UADInputConfigData* InputConfig = CastChecked<UADInputConfigData>(InAsset);
	bool bAnyError = false;

	for (int32 EntryIndex = 0; EntryIndex < InputConfig->MappingContexts.Num(); ++EntryIndex)
	{
		if (InputConfig->MappingContexts[EntryIndex].MappingContext == nullptr)
		{
			bAnyError = true;
			AssetFails(InAsset, FText::Format(
				LOCTEXT("NullMappingContext", "MappingContexts #{0} 未指定 MappingContext。"),
				FText::AsNumber(EntryIndex)));
		}
	}

	TSet<FGameplayTag> SeenInputTags;
	for (int32 BindingIndex = 0; BindingIndex < InputConfig->AbilityInputBindings.Num(); ++BindingIndex)
	{
		const FADAbilityInputBinding& Binding = InputConfig->AbilityInputBindings[BindingIndex];
		if (Binding.InputAction == nullptr || !Binding.InputTag.IsValid())
		{
			bAnyError = true;
			AssetFails(InAsset, FText::Format(
				LOCTEXT("InvalidBinding", "输入绑定 #{0} 缺少 InputAction 或 InputTag，运行时无法分发。"),
				FText::AsNumber(BindingIndex)));
			continue;
		}

		bool bAlreadySeen = false;
		SeenInputTags.Add(Binding.InputTag, &bAlreadySeen);
		if (bAlreadySeen)
		{
			AssetWarning(InAsset, FText::Format(
				LOCTEXT("DuplicateInputTag", "InputTag {0} 被多个绑定使用，分发时只有第一个匹配生效。"),
				FText::FromName(Binding.InputTag.GetTagName())));
		}
	}

	if (!bAnyError)
	{
		AssetPasses(InAsset);
	}

	return bAnyError ? EDataValidationResult::Invalid : EDataValidationResult::Valid;
}

// ---------------------------------------------------------------------------
// UADAssetValidator_EnemyConfig
// ---------------------------------------------------------------------------

bool UADAssetValidator_EnemyConfig::CanValidateAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& InContext) const
{
	return Cast<UADEnemyConfigData>(InAsset) != nullptr;
}

EDataValidationResult UADAssetValidator_EnemyConfig::ValidateLoadedAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& Context)
{
	const UADEnemyConfigData* EnemyConfig = CastChecked<UADEnemyConfigData>(InAsset);
	bool bAnyError = false;

	// 资产边界规则：敌人不得依赖玩家角色目录下的具体 Ability 资产（C++ 原生类除外）。
	static const TArray<FString> ForbiddenPathPrefixes = {
		TEXT("/Game/ActionDemo/Character/Player"),
		TEXT("/Game/ActionDemo/Characters/BaseMan"),
		TEXT("/Game/ActionDemo/Characters/Feixue")
	};

	for (const TSubclassOf<UADGameplayAbility>& AbilityClass : EnemyConfig->StartupAbilities)
	{
		const UClass* AbilityClassObject = AbilityClass.Get();
		if (AbilityClassObject == nullptr)
		{
			AssetWarning(InAsset, LOCTEXT("NullStartupAbility", "StartupAbilities 存在空条目。"));
			continue;
		}

		const FString ClassPackageName = AbilityClassObject->GetPackage() != nullptr ? AbilityClassObject->GetPackage()->GetName() : FString();
		for (const FString& ForbiddenPrefix : ForbiddenPathPrefixes)
		{
			if (ClassPackageName.StartsWith(ForbiddenPrefix))
			{
				bAnyError = true;
				AssetFails(InAsset, FText::Format(
					LOCTEXT("CrossFactionAbility", "敌人配置引用了玩家角色目录下的 Ability：{0}。请改用共享目录或敌人专属 Ability。"),
					FText::FromString(ClassPackageName)));
				break;
			}
		}
	}

	if (!bAnyError)
	{
		AssetPasses(InAsset);
	}

	return bAnyError ? EDataValidationResult::Invalid : EDataValidationResult::Valid;
}

#undef LOCTEXT_NAMESPACE
