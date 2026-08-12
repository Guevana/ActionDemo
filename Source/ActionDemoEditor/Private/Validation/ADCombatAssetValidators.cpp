#include "Validation/ADCombatAssetValidators.h"

#include "AbilitySystem/Data/ADCombatActionData.h"
#include "AbilitySystem/Abilities/ADGameplayAbility.h"
#include "Animation/AnimMontage.h"
#include "Animation/Notifies/ADAnimNotify_AttackFinished.h"
#include "AnimNotifyState_MotionWarping.h"
#include "Character/Enemy/ADEnemyConfigData.h"
#include "Character/Data/ADCharacterDefinition.h"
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

// ---------------------------------------------------------------------------
// UADAssetValidator_CharacterDefinition
// ---------------------------------------------------------------------------

bool UADAssetValidator_CharacterDefinition::CanValidateAsset_Implementation(
	const FAssetData& InAssetData,
	UObject* InAsset,
	FDataValidationContext& InContext) const
{
	return Cast<UADCharacterDefinition>(InAsset) != nullptr;
}

EDataValidationResult UADAssetValidator_CharacterDefinition::ValidateLoadedAsset_Implementation(
	const FAssetData& InAssetData,
	UObject* InAsset,
	FDataValidationContext& Context)
{
	const UADCharacterDefinition* Definition = CastChecked<UADCharacterDefinition>(InAsset);
	bool bAnyError = false;

	if (Definition->AttributeSetClass == nullptr)
	{
		bAnyError = true;
		AssetFails(InAsset, LOCTEXT("MissingAttributeSetClass", "CharacterDefinition 未指定 AttributeSetClass，角色无法完成属性初始化。"));
	}

	TSet<const UADAbilitySet*> SeenAbilitySets;
	TSet<UClass*> GrantedAbilityClasses;
	TSet<FGameplayTag> GrantedInputTags;
	for (int32 SetIndex = 0; SetIndex < Definition->AbilitySets.Num(); ++SetIndex)
	{
		const UADAbilitySet* AbilitySet = Definition->AbilitySets[SetIndex];
		if (AbilitySet == nullptr)
		{
			bAnyError = true;
			AssetFails(InAsset, FText::Format(
				LOCTEXT("NullAbilitySet", "AbilitySets #{0} 为空。"),
				FText::AsNumber(SetIndex)));
			continue;
		}

		if (SeenAbilitySets.Contains(AbilitySet))
		{
			bAnyError = true;
			AssetFails(InAsset, FText::Format(
				LOCTEXT("DuplicateAbilitySet", "AbilitySet {0} 被重复配置，会造成重复授予。"),
				FText::FromString(GetNameSafe(AbilitySet))));
			continue;
		}
		SeenAbilitySets.Add(AbilitySet);

		TSet<UClass*> AbilityClassesInSet;
		TMap<UClass*, FGameplayTag> AbilityActionTags;
		for (int32 AbilityIndex = 0; AbilityIndex < AbilitySet->Abilities.Num(); ++AbilityIndex)
		{
			UClass* AbilityClass = AbilitySet->Abilities[AbilityIndex].AbilityClass.Get();
			if (AbilityClass == nullptr)
			{
				bAnyError = true;
				AssetFails(InAsset, FText::Format(
					LOCTEXT("NullAbilityClass", "AbilitySet {0} 的 Abilities #{1} 为空。"),
					FText::FromString(GetNameSafe(AbilitySet)),
					FText::AsNumber(AbilityIndex)));
				continue;
			}

			if (GrantedAbilityClasses.Contains(AbilityClass))
			{
				bAnyError = true;
				AssetFails(InAsset, FText::Format(
					LOCTEXT("DuplicateAbilityClass", "Ability {0} 出现在多个授予条目中，会造成重复授予。"),
					FText::FromString(GetNameSafe(AbilityClass))));
			}
			GrantedAbilityClasses.Add(AbilityClass);
			AbilityClassesInSet.Add(AbilityClass);

			const UADGameplayAbility* AbilityCDO = Cast<UADGameplayAbility>(AbilityClass->GetDefaultObject());
			if (AbilityCDO != nullptr)
			{
				if (AbilityCDO->InputTag.IsValid())
				{
					GrantedInputTags.Add(AbilityCDO->InputTag);
				}
				if (AbilityCDO->AbilityTag.IsValid())
				{
					AbilityActionTags.Add(AbilityClass, AbilityCDO->AbilityTag);
				}
			}
		}

		TSet<FGameplayTag> SeenActionTags;
		TSet<UClass*> MappedAbilityClasses;
		for (int32 BindingIndex = 0; BindingIndex < AbilitySet->ActionBindings.Num(); ++BindingIndex)
		{
			const FADAbilitySetActionBinding& ActionBinding = AbilitySet->ActionBindings[BindingIndex];
			UClass* AbilityClass = ActionBinding.AbilityClass.Get();
			if (!ActionBinding.ActionTag.IsValid() || AbilityClass == nullptr)
			{
				bAnyError = true;
				AssetFails(InAsset, FText::Format(
					LOCTEXT("InvalidActionBinding", "AbilitySet {0} 的 ActionBindings #{1} 缺少 ActionTag 或 AbilityClass。"),
					FText::FromString(GetNameSafe(AbilitySet)),
					FText::AsNumber(BindingIndex)));
				continue;
			}

			if (!AbilityClassesInSet.Contains(AbilityClass))
			{
				bAnyError = true;
				AssetFails(InAsset, FText::Format(
					LOCTEXT("ActionBindingNotGranted", "AbilitySet {0} 的 ActionBinding {1} 指向未在 Abilities 中授予的 Ability {2}。"),
					FText::FromString(GetNameSafe(AbilitySet)),
					FText::FromName(ActionBinding.ActionTag.GetTagName()),
					FText::FromString(GetNameSafe(AbilityClass))));
			}

			bool bDuplicateActionTag = false;
			SeenActionTags.Add(ActionBinding.ActionTag, &bDuplicateActionTag);
			if (bDuplicateActionTag)
			{
				bAnyError = true;
				AssetFails(InAsset, FText::Format(
					LOCTEXT("DuplicateActionBindingTag", "AbilitySet {0} 的动作标签 {1} 被重复映射。"),
					FText::FromString(GetNameSafe(AbilitySet)),
					FText::FromName(ActionBinding.ActionTag.GetTagName())));
			}

			bool bDuplicateAbilityClass = false;
			MappedAbilityClasses.Add(AbilityClass, &bDuplicateAbilityClass);
			if (bDuplicateAbilityClass)
			{
				bAnyError = true;
				AssetFails(InAsset, FText::Format(
					LOCTEXT("DuplicateActionBindingAbility", "AbilitySet {0} 的 Ability {1} 被映射到多个动作标签。"),
					FText::FromString(GetNameSafe(AbilitySet)),
					FText::FromString(GetNameSafe(AbilityClass))));
			}

			if (const FGameplayTag* ExpectedActionTag = AbilityActionTags.Find(AbilityClass);
				ExpectedActionTag == nullptr || *ExpectedActionTag != ActionBinding.ActionTag)
			{
				bAnyError = true;
				AssetFails(InAsset, FText::Format(
					LOCTEXT("ActionBindingTagMismatch", "AbilitySet {0} 的 ActionBinding {1} 与 Ability {2} CDO 的 AbilityTag 不一致。"),
					FText::FromString(GetNameSafe(AbilitySet)),
					FText::FromName(ActionBinding.ActionTag.GetTagName()),
					FText::FromString(GetNameSafe(AbilityClass))));
			}
		}

		for (const TPair<UClass*, FGameplayTag>& AbilityActionTag : AbilityActionTags)
		{
			if (!MappedAbilityClasses.Contains(AbilityActionTag.Key))
			{
				bAnyError = true;
				AssetFails(InAsset, FText::Format(
					LOCTEXT("MissingActionBinding", "AbilitySet {0} 的 Ability {1} 声明了 AbilityTag {2}，但没有 ActionBinding。"),
					FText::FromString(GetNameSafe(AbilitySet)),
					FText::FromString(GetNameSafe(AbilityActionTag.Key)),
					FText::FromName(AbilityActionTag.Value.GetTagName())));
			}
		}
	}

	if (Definition->InputConfig != nullptr)
	{
		for (int32 BindingIndex = 0; BindingIndex < Definition->InputConfig->AbilityInputBindings.Num(); ++BindingIndex)
		{
			const FADAbilityInputBinding& Binding = Definition->InputConfig->AbilityInputBindings[BindingIndex];
			if (Binding.DispatchMode != EADInputDispatchMode::DirectAbility || !Binding.InputTag.IsValid())
			{
				continue;
			}

			if (!GrantedInputTags.Contains(Binding.InputTag))
			{
				bAnyError = true;
				AssetFails(InAsset, FText::Format(
					LOCTEXT("UnclosedDirectAbilityBinding", "DirectAbility 输入绑定 #{0}（{1}）在 AbilitySets 中没有同 InputTag 的已授予 Ability。"),
					FText::AsNumber(BindingIndex),
					FText::FromName(Binding.InputTag.GetTagName())));
			}
		}
	}

	for (int32 EffectIndex = 0; EffectIndex < Definition->StartupGameplayEffects.Num(); ++EffectIndex)
	{
		if (Definition->StartupGameplayEffects[EffectIndex].GameplayEffectClass == nullptr)
		{
			bAnyError = true;
			AssetFails(InAsset, FText::Format(
				LOCTEXT("NullStartupEffect", "StartupGameplayEffects #{0} 为空。"),
				FText::AsNumber(EffectIndex)));
		}
	}

	if (!Definition->WeaponSpawnConfigs.IsEmpty() && !Definition->WeaponSpawnConfigs.IsValidIndex(Definition->InitialWeaponIndex))
	{
		bAnyError = true;
		AssetFails(InAsset, LOCTEXT("InvalidInitialWeaponIndex", "InitialWeaponIndex 超出 WeaponSpawnConfigs 范围。"));
	}

	if (!bAnyError)
	{
		AssetPasses(InAsset);
	}

	return bAnyError ? EDataValidationResult::Invalid : EDataValidationResult::Valid;
}

#undef LOCTEXT_NAMESPACE
