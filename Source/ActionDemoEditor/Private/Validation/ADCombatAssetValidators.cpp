#include "Validation/ADCombatAssetValidators.h"

#include "AbilitySystem/Data/ADCombatActionData.h"
#include "AbilitySystem/Abilities/ADGameplayAbility.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_Jump.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/Notifies/ADAnimNotify_AerialDescent.h"
#include "Animation/Notifies/ADAnimNotify_AttackFinished.h"
#include "AnimNotifyState_MotionWarping.h"
#include "Character/Data/ADCharacterDefinition.h"
#include "Character/Data/ADAerialCombatConfigData.h"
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
	const FADAerialActionSettings& AerialSettings = ActionData->AerialSettings;
	const bool bImmediateLoopDescent = AerialSettings.UsesImmediateLoopDescent();

	if (bImmediateLoopDescent && !AerialSettings.IsAerialAction())
	{
		bAnyError = true;
		AssetFails(InAsset, LOCTEXT(
			"ImmediateDescentRequiresAerialAction",
			"ImmediateLoopUntilLanding 只能用于 Role 非 None 的空中动作。"));
	}

	if (bImmediateLoopDescent && (!ActionData->bAutoPlayMontage || ActionData->AttackMontage == nullptr))
	{
		bAnyError = true;
		AssetFails(InAsset, LOCTEXT(
			"ImmediateDescentRequiresAutoMontage",
			"ImmediateLoopUntilLanding 必须启用自动播放并配置攻击 Montage。"));
	}

	if (bImmediateLoopDescent
		&& (AerialSettings.StartSectionName.IsNone()
			|| AerialSettings.LoopSectionName.IsNone()
			|| AerialSettings.LandingSectionName.IsNone()
			|| AerialSettings.StartSectionName == AerialSettings.LoopSectionName
			|| AerialSettings.StartSectionName == AerialSettings.LandingSectionName
			|| AerialSettings.LoopSectionName == AerialSettings.LandingSectionName))
	{
		bAnyError = true;
		AssetFails(InAsset, LOCTEXT(
			"ImmediateDescentInvalidSectionNames",
			"下落攻击的 Start、Loop、Landing Section 名必须有效且互不相同。"));
	}

	if (ActionData->AttackMontage != nullptr && ActionData->bAutoPlayMontage)
	{
		const UAnimMontage* Montage = ActionData->AttackMontage;
		int32 StartSectionIndex = INDEX_NONE;
		int32 LoopSectionIndex = INDEX_NONE;
		int32 LandingSectionIndex = INDEX_NONE;
		if (bImmediateLoopDescent)
		{
			StartSectionIndex = Montage->GetSectionIndex(AerialSettings.StartSectionName);
			LoopSectionIndex = Montage->GetSectionIndex(AerialSettings.LoopSectionName);
			LandingSectionIndex = Montage->GetSectionIndex(AerialSettings.LandingSectionName);
			if (StartSectionIndex == INDEX_NONE || LoopSectionIndex == INDEX_NONE || LandingSectionIndex == INDEX_NONE)
			{
				bAnyError = true;
				AssetFails(InAsset, FText::Format(
					LOCTEXT("ImmediateDescentMissingSections", "下落攻击 Montage {0} 必须包含配置的 Start、Loop 和 Landing Section。"),
					FText::FromString(GetNameSafe(Montage))));
			}
			else
			{
				const bool bStartEntersLoop = Montage->CompositeSections[StartSectionIndex].NextSectionName == AerialSettings.LoopSectionName;
				const bool bLoopRepeats = Montage->CompositeSections[LoopSectionIndex].NextSectionName == AerialSettings.LoopSectionName;
				if (!bStartEntersLoop || !bLoopRepeats)
				{
					bAnyError = true;
					AssetFails(InAsset, FText::Format(
						LOCTEXT("ImmediateDescentInvalidSectionFlow", "下落攻击 Montage {0} 必须配置 Start→Loop 且 Loop→Loop。"),
						FText::FromString(GetNameSafe(Montage))));
				}
			}
		}

		bool bHasAttackFinishedNotify = false;
		bool bHasAttackFinishedNotifyInLandingSection = false;
		bool bHasAttackFinishedNotifyOutsideLandingSection = false;
		bool bHasAerialDescentNotify = false;
		bool bHasAerialAnchorWarpNotify = false;
		for (const FAnimNotifyEvent& NotifyEvent : Montage->Notifies)
		{
			if (Cast<UADAnimNotify_AttackFinished>(NotifyEvent.Notify) != nullptr)
			{
				bHasAttackFinishedNotify = true;
				if (bImmediateLoopDescent)
				{
					const bool bNotifyIsInLandingSection = LandingSectionIndex != INDEX_NONE
						&& Montage->GetSectionIndexFromPosition(NotifyEvent.GetTriggerTime()) == LandingSectionIndex;
					bHasAttackFinishedNotifyInLandingSection |= bNotifyIsInLandingSection;
					bHasAttackFinishedNotifyOutsideLandingSection |= !bNotifyIsInLandingSection;
				}
			}
			if (Cast<UADAnimNotify_AerialDescent>(NotifyEvent.Notify) != nullptr)
			{
				bHasAerialDescentNotify = true;
			}

			const UAnimNotifyState_MotionWarping* WarpNotify = Cast<UAnimNotifyState_MotionWarping>(NotifyEvent.NotifyStateClass);
			const URootMotionModifier_Warp* WarpModifier = WarpNotify != nullptr
				? Cast<URootMotionModifier_Warp>(WarpNotify->RootMotionModifier)
				: nullptr;
			if (WarpModifier != nullptr && WarpModifier->WarpTargetName == ADAerialCombat::WarpTargetName)
			{
				bHasAerialAnchorWarpNotify = true;
			}
		}

		if (!bHasAttackFinishedNotify)
		{
			bAnyError = true;
			AssetFails(InAsset, FText::Format(
				LOCTEXT("MissingAttackFinished", "攻击 Montage {0} 缺少 AD Attack Finished 通知：攻击 Ability 将永久占用动作所有权，直到被取消。"),
				FText::FromString(GetNameSafe(ActionData->AttackMontage))));
		}

		if (bImmediateLoopDescent
			&& (!bHasAttackFinishedNotifyInLandingSection || bHasAttackFinishedNotifyOutsideLandingSection))
		{
			bAnyError = true;
			AssetFails(InAsset, FText::Format(
				LOCTEXT("ImmediateDescentFinishedOutsideLanding", "下落攻击 Montage {0} 的 AD Attack Finished 只能放在 Landing Section 内。"),
				FText::FromString(GetNameSafe(Montage))));
		}

		if (AerialSettings.RequiresDescentNotify() && !bHasAerialDescentNotify)
		{
			bAnyError = true;
			AssetFails(InAsset, FText::Format(
				LOCTEXT("MissingAerialDescent", "空中攻击 Montage {0} 缺少 AD Aerial Descent 通知，运行时无法锁定下坠阶段。"),
				FText::FromString(GetNameSafe(ActionData->AttackMontage))));
		}

		if (AerialSettings.IsAerialAction()
			&& AerialSettings.bNormalizeHeightOnStart
			&& !bHasAerialAnchorWarpNotify)
		{
			bAnyError = true;
			AssetFails(InAsset, FText::Format(
				LOCTEXT("MissingAerialAnchorWarp", "空中攻击 Montage {0} 启用了高度校准，但缺少 Warp Target 为 AerialAnchor 的 Motion Warping Notify。"),
				FText::FromString(GetNameSafe(ActionData->AttackMontage))));
		}

		if (AerialSettings.IsAerialAction())
		{
			for (const FSlotAnimationTrack& SlotTrack : ActionData->AttackMontage->SlotAnimTracks)
			{
				for (const FAnimSegment& Segment : SlotTrack.AnimTrack.AnimSegments)
				{
					const UAnimSequence* Sequence = Cast<UAnimSequence>(Segment.GetAnimReference());
					if (Sequence != nullptr && !Sequence->bEnableRootMotion)
					{
						bAnyError = true;
						AssetFails(InAsset, FText::Format(
							LOCTEXT("AerialSequenceRootMotionDisabled", "空中 Montage 引用的序列 {0} 未启用 Root Motion，Z 轴位移不会由动画驱动。"),
							FText::FromString(GetNameSafe(Sequence))));
					}
				}
			}
		}

		if (ActionData->bUpdateLockOnWarpTargetOnCommit && !ActionData->LockOnWarpTargetName.IsNone())
		{
			for (const FAnimNotifyEvent& NotifyEvent : Montage->Notifies)
			{
				const UAnimNotifyState_MotionWarping* WarpNotify = Cast<UAnimNotifyState_MotionWarping>(NotifyEvent.NotifyStateClass);
				const URootMotionModifier_Warp* WarpModifier = WarpNotify != nullptr ? Cast<URootMotionModifier_Warp>(WarpNotify->RootMotionModifier) : nullptr;
				if (WarpModifier != nullptr)
				{
					const FName NotifyWarpTargetName = WarpModifier->WarpTargetName;
					const bool bKnownAerialTarget = AerialSettings.IsAerialAction()
						&& NotifyWarpTargetName == ADAerialCombat::WarpTargetName;
					if (!NotifyWarpTargetName.IsNone() && NotifyWarpTargetName != ActionData->LockOnWarpTargetName && !bKnownAerialTarget)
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

	if (AerialSettings.IsAerialAction() && !AerialSettings.ComboFamilyTag.IsValid())
	{
		bAnyError = true;
		AssetFails(InAsset, LOCTEXT("MissingAerialComboFamily", "空中动作必须配置 ComboFamilyTag，运行时据此禁止 Common/Burst 跨族续段。"));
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
	const bool bIsEnemyDefinition = InAssetData.PackageName.ToString().StartsWith(TEXT("/Game/ActionDemo/Enemies/"));
	static const TArray<FString> ForbiddenPlayerAbilityPathPrefixes = {
		TEXT("/Game/ActionDemo/Characters/BaseMan"),
		TEXT("/Game/ActionDemo/Characters/Feixue")
	};

	if (Definition->AttributeSetClass == nullptr)
	{
		bAnyError = true;
		AssetFails(InAsset, LOCTEXT("MissingAttributeSetClass", "CharacterDefinition 未指定 AttributeSetClass，角色无法完成属性初始化。"));
	}

	if (const UADAerialCombatConfigData* AerialConfig = Definition->AerialCombatConfig)
	{
		if (AerialConfig->FixedJumpHeight <= 0.0f
			|| AerialConfig->TargetGroundClearance <= 0.0f
			|| AerialConfig->FloorProbeDistance <= 0.0f
			|| AerialConfig->LandingDetectionDistance <= 0.0f
			|| AerialConfig->ImmediateLoopMinimumDescentSpeed <= 0.0f
			|| AerialConfig->LandingMontageBlendOutTime < 0.0f)
		{
			bAnyError = true;
			AssetFails(InAsset, LOCTEXT(
				"InvalidAerialCombatConfig",
				"AerialCombatConfig 的固定跳跃高度、目标离地高度、探地距离、落地检测距离和循环下落最小速度必须大于 0，落地混出时间不得小于 0。"));
		}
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

			if (bIsEnemyDefinition)
			{
				const FString ClassPackageName = AbilityClass->GetPackage() != nullptr ? AbilityClass->GetPackage()->GetName() : FString();
				for (const FString& ForbiddenPrefix : ForbiddenPlayerAbilityPathPrefixes)
				{
					if (ClassPackageName.StartsWith(ForbiddenPrefix))
					{
						bAnyError = true;
						AssetFails(InAsset, FText::Format(
							LOCTEXT("EnemyDefinitionCrossFactionAbility", "敌人 CharacterDefinition 引用了玩家角色目录下的 Ability：{0}。请改用共享目录或敌人专属 Ability。"),
							FText::FromString(ClassPackageName)));
						break;
					}
				}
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

			// 校验测试可使用未完成链接的 UBlueprintGeneratedClass 验证路径边界；
			// 这类类没有 CDO 构造函数，不能读取其 Ability 默认值。
			const UADGameplayAbility* AbilityCDO = AbilityClass->ClassConstructor != nullptr
				? Cast<UADGameplayAbility>(AbilityClass->GetDefaultObject())
				: nullptr;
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

				if (const UADGameplayAbility_Jump* JumpCDO = Cast<UADGameplayAbility_Jump>(AbilityCDO))
				{
					const UAnimMontage* StandingMontage = JumpCDO->GetStandingJumpMontage();
					const UAnimMontage* ForwardMontage = JumpCDO->GetForwardJumpMontage();
					if (StandingMontage == nullptr || ForwardMontage == nullptr)
					{
						bAnyError = true;
						AssetFails(InAsset, FText::Format(
							LOCTEXT("JumpMontageMissing", "Jump Ability {0} 必须同时配置原地跳和有移动输入时的前跳 Montage。"),
							FText::FromString(GetNameSafe(AbilityClass))));
					}
					else if (StandingMontage == ForwardMontage)
					{
						bAnyError = true;
						AssetFails(InAsset, FText::Format(
							LOCTEXT("JumpMontagesIdentical", "Jump Ability {0} 的原地跳和前跳不能引用同一个 Montage。"),
							FText::FromString(GetNameSafe(AbilityClass))));
					}

					auto ValidateJumpRootMotion = [this, InAsset, &bAnyError, AbilityClass](const UAnimMontage* Montage)
					{
						if (Montage == nullptr)
						{
							return;
						}

						bool bHasSequence = false;
						for (const FSlotAnimationTrack& SlotTrack : Montage->SlotAnimTracks)
						{
							for (const FAnimSegment& Segment : SlotTrack.AnimTrack.AnimSegments)
							{
								const UAnimSequence* Sequence = Cast<UAnimSequence>(Segment.GetAnimReference());
								if (Sequence == nullptr)
								{
									continue;
								}
								bHasSequence = true;
								if (!Sequence->bEnableRootMotion)
								{
									bAnyError = true;
									AssetFails(InAsset, FText::Format(
										LOCTEXT("JumpSequenceRootMotionDisabled", "Jump Ability {0} 的 Montage {1} 引用序列 {2}，但该序列未启用 Root Motion。"),
										FText::FromString(GetNameSafe(AbilityClass)),
										FText::FromString(GetNameSafe(Montage)),
										FText::FromString(GetNameSafe(Sequence))));
								}
							}
						}
						if (!bHasSequence)
						{
							bAnyError = true;
							AssetFails(InAsset, FText::Format(
								LOCTEXT("JumpMontageEmpty", "Jump Ability {0} 的 Montage {1} 没有可播放的 Animation Sequence。"),
								FText::FromString(GetNameSafe(AbilityClass)),
								FText::FromString(GetNameSafe(Montage))));
						}
					};
					ValidateJumpRootMotion(StandingMontage);
					ValidateJumpRootMotion(ForwardMontage);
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
