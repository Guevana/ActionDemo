#include "Validation/ADCombatAssetValidators.h"
#include "Components/Combat/ADAttackPredictionData.h"

#include "AbilitySystem/Data/ADCombatActionData.h"
#include "AbilitySystem/Effects/ADGameplayEffect_CombatStyle.h"
#include "AbilitySystem/Effects/ADGameplayEffect_Sprint.h"
#include "AbilitySystem/Abilities/ADGameplayAbility.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_AttackBase.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_AerialAttackBase.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_Dodge.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_Jump.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_LandingAttack.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_Sprint.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_StyleSwitch.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/Notifies/ADAnimNotify_AerialDescent.h"
#include "Animation/Notifies/ADAnimNotify_AttackFinished.h"
#include "Animation/Notifies/ADAnimNotify_DodgeFinished.h"
#include "Animation/Notifies/ADAnimNotifyState_HitDetection.h"
#include "Animation/Notifies/ADAnimNotifyState_CameraFrame.h"
#include "Animation/Notifies/ADAnimNotifyState_CombatSequence.h"
#include "Animation/Notifies/ADAnimNotifyState_MotionWarping.h"
#include "Animation/Notifies/ADAnimNotify_CombatAudio.h"
#include "Animation/Notifies/ADAnimNotify_CombatVFX.h"
#include "Animation/Notifies/ADAnimNotifyState_CombatVFX.h"
#include "Components/Audio/ADCombatAudioProfile.h"
#include "Components/VFX/ADCombatVFXProfile.h"
#include "Components/Combat/ADCombatProjectile.h"
#include "Components/Combat/ADHitDetectionProfile.h"
#include "AnimNotifyState_MotionWarping.h"
#include "Character/Data/ADCharacterDefinition.h"
#include "Character/Player/ADPlayerCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Character/Enemy/ADEnemyHitReactionConfigData.h"
#include "Engine/Blueprint.h"
#include "Input/Data/ADInputConfigData.h"
#include "InputAction.h"
#include "InputTriggers.h"
#include "LevelSequence.h"
#include "MovieScene.h"
#include "Sections/MovieSceneSlomoSection.h"
#include "Tracks/MovieSceneCameraCutTrack.h"
#include "Tracks/MovieSceneSlomoTrack.h"
#include "RootMotionModifier.h"
#include "StateTree.h"
#include "StateTreeEditorData.h"
#include "StateTreeState.h"
#include "Tree/StateTree/Conditions/ADStateTreeCondition_BufferedInputMatchesTag.h"
#include "Tree/StateTree/Tasks/ADStateTreeTask_PlayCombatAbility.h"
#include "UI/Data/ADCombatUIConfigData.h"

#define LOCTEXT_NAMESPACE "ADCombatAssetValidators"

namespace
{
struct FADNotifyWindow
{
	float StartTime = 0.0f;
	float EndTime = 0.0f;
};

bool DoNotifyWindowsOverlap(const FADNotifyWindow& A, const FADNotifyWindow& B)
{
	return A.StartTime < B.EndTime && B.StartTime < A.EndTime;
}

void AddCombatSequenceErrors(
	const UAnimSequenceBase* Animation,
	const FAnimNotifyEvent& NotifyEvent,
	TArray<FText>& OutErrors)
{
	const UADAnimNotifyState_CombatSequence* Notify = Cast<UADAnimNotifyState_CombatSequence>(NotifyEvent.NotifyStateClass);
	if (Notify == nullptr)
	{
		return;
	}

	const ULevelSequence* Sequence = Notify->Sequence;
	if (Sequence == nullptr)
	{
		OutErrors.Add(FText::Format(
			LOCTEXT("CombatSequenceMissing", "动画 {0} 的 AD Combat Sequence 未配置 Level Sequence。"),
			FText::FromString(GetNameSafe(Animation))));
		return;
	}

	const UMovieScene* MovieScene = Sequence->GetMovieScene();
	if (MovieScene == nullptr || MovieScene->GetPlaybackRange().IsEmpty())
	{
		OutErrors.Add(FText::Format(
			LOCTEXT("CombatSequenceRangeInvalid", "动画 {0} 引用的 Sequence {1} 播放范围无效。"),
			FText::FromString(GetNameSafe(Animation)), FText::FromString(GetNameSafe(Sequence))));
		return;
	}

	const UMovieSceneTrack* CameraCutTrack = MovieScene->GetCameraCutTrack();
	if (CameraCutTrack == nullptr || CameraCutTrack->GetAllSections().IsEmpty())
	{
		OutErrors.Add(FText::Format(
			LOCTEXT("CombatSequenceCameraCutMissing", "动画 {0} 引用的 Sequence {1} 缺少 Camera Cut。"),
			FText::FromString(GetNameSafe(Animation)), FText::FromString(GetNameSafe(Sequence))));
	}

	const TRange<FFrameNumber> PlaybackRange = MovieScene->GetPlaybackRange();
	const int32 PlaybackFrames = PlaybackRange.GetUpperBoundValue().Value - PlaybackRange.GetLowerBoundValue().Value;
	const double SequenceSeconds = MovieScene->GetTickResolution().AsSeconds(FFrameTime(PlaybackFrames));
	const double DisplayFrameSeconds = MovieScene->GetDisplayRate().AsInterval();
	if (FMath::Abs(NotifyEvent.GetDuration() - SequenceSeconds) > DisplayFrameSeconds + UE_KINDA_SMALL_NUMBER)
	{
		OutErrors.Add(FText::Format(
			LOCTEXT("CombatSequenceDurationMismatch", "动画 {0} 的 AD Combat Sequence 窗口时长与 Sequence {1} 相差超过一个显示帧。"),
			FText::FromString(GetNameSafe(Animation)), FText::FromString(GetNameSafe(Sequence))));
	}

	for (const UMovieSceneTrack* Track : MovieScene->GetTracks())
	{
		const UMovieSceneSlomoTrack* SlomoTrack = Cast<UMovieSceneSlomoTrack>(Track);
		if (SlomoTrack == nullptr)
		{
			continue;
		}
		for (const UMovieSceneSection* Section : SlomoTrack->GetAllSections())
		{
			const UMovieSceneSlomoSection* SlomoSection = Cast<UMovieSceneSlomoSection>(Section);
			if (SlomoSection == nullptr)
			{
				continue;
			}
			const TOptional<float> DefaultValue = SlomoSection->FloatCurve.GetDefault();
			bool bHasNonPositiveValue = DefaultValue.IsSet() && DefaultValue.GetValue() <= 0.0f;
			for (const FMovieSceneFloatValue& Value : SlomoSection->FloatCurve.GetValues())
			{
				bHasNonPositiveValue |= Value.Value <= 0.0f;
			}
			if (bHasNonPositiveValue)
			{
				OutErrors.Add(FText::Format(
					LOCTEXT("CombatSequenceSlomoInvalid", "Sequence {0} 的 Slow Motion Track 包含非正值。"),
					FText::FromString(GetNameSafe(Sequence))));
			}
		}
	}
}

bool IsPositiveBoxExtent(const FVector& Extent)
{
	return Extent.X > 0.0f && Extent.Y > 0.0f && Extent.Z > 0.0f;
}

void AddRootMotionErrors(
	const UAnimMontage* Montage,
	const FString& AbilityName,
	const FString& ContextName,
	TArray<FText>& OutErrors)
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
				OutErrors.Add(FText::Format(
					LOCTEXT("AbilitySequenceRootMotionDisabled", "Ability {0} 的 {1} Montage {2} 引用序列 {3}，但该序列未启用 Root Motion。"),
					FText::FromString(AbilityName), FText::FromString(ContextName),
					FText::FromString(GetNameSafe(Montage)), FText::FromString(GetNameSafe(Sequence))));
			}
		}
	}

	if (!bHasSequence)
	{
		OutErrors.Add(FText::Format(
			LOCTEXT("AbilityMontageEmpty", "Ability {0} 的 {1} Montage {2} 没有可播放的 Animation Sequence。"),
			FText::FromString(AbilityName), FText::FromString(ContextName), FText::FromString(GetNameSafe(Montage))));
	}
}

void AddDodgeMontageErrors(
	const UAnimMontage* Montage,
	const FString& AbilityName,
	const FString& ContextName,
	TArray<FText>& OutErrors)
{
	if (Montage == nullptr)
	{
		return;
	}

	AddRootMotionErrors(Montage, AbilityName, ContextName, OutErrors);
	const bool bHasDodgeFinished = Montage->Notifies.ContainsByPredicate([](const FAnimNotifyEvent& NotifyEvent)
	{
		return Cast<UADAnimNotify_DodgeFinished>(NotifyEvent.Notify) != nullptr;
	});
	if (!bHasDodgeFinished)
	{
		OutErrors.Add(FText::Format(
			LOCTEXT("DodgeFinishedNotifyMissing", "Dodge Ability {0} 的 {1} Montage {2} 缺少 AD Dodge Finished。"),
			FText::FromString(AbilityName), FText::FromString(ContextName),
			FText::FromString(GetNameSafe(Montage))));
	}
}

void AddAbilityConfigurationErrors(const UADGameplayAbility* AbilityCDO, TArray<FText>& OutErrors)
{
	if (AbilityCDO == nullptr)
	{
		return;
	}

	const FString AbilityName = GetNameSafe(AbilityCDO->GetClass());
	FString MechanicConfigurationError;
	if (!AbilityCDO->ActivationConditions.HasValidConfiguration(&MechanicConfigurationError))
	{
		OutErrors.Add(FText::Format(
			LOCTEXT("AbilityActivationConditionsInvalid", "Ability {0} 的 ActivationConditions 无效：{1}"),
			FText::FromString(AbilityName), FText::FromString(MechanicConfigurationError)));
	}
	const auto AddMechanicRuleErrors = [&AbilityName, &MechanicConfigurationError, &OutErrors](
		const TArray<FADAbilitySuccessfulEndRule>& Rules,
		const FText& RuleSetName)
	{
		for (int32 RuleIndex = 0; RuleIndex < Rules.Num(); ++RuleIndex)
		{
			const FADAbilitySuccessfulEndRule& Rule = Rules[RuleIndex];
			MechanicConfigurationError.Reset();
			if (!Rule.Conditions.HasValidConfiguration(&MechanicConfigurationError))
			{
				OutErrors.Add(FText::Format(
					LOCTEXT("AbilityMechanicRuleConditionsInvalid", "Ability {0} 的 {1} #{2} 条件无效：{3}"),
					FText::FromString(AbilityName), RuleSetName, FText::AsNumber(RuleIndex),
					FText::FromString(MechanicConfigurationError)));
			}
			if (Rule.EffectsToApply.IsEmpty() && Rule.EffectsToRemove.IsEmpty())
			{
				OutErrors.Add(FText::Format(
					LOCTEXT("AbilityMechanicRuleEmpty", "Ability {0} 的 {1} #{2} 没有应用或移除任何 GameplayEffect。"),
					FText::FromString(AbilityName), RuleSetName, FText::AsNumber(RuleIndex)));
			}
			for (int32 EffectIndex = 0; EffectIndex < Rule.EffectsToApply.Num(); ++EffectIndex)
			{
				if (Rule.EffectsToApply[EffectIndex] == nullptr)
				{
					OutErrors.Add(FText::Format(
						LOCTEXT("AbilityMechanicApplyEffectNull", "Ability {0} 的 {1} #{2} EffectsToApply #{3} 为空。"),
						FText::FromString(AbilityName), RuleSetName, FText::AsNumber(RuleIndex),
						FText::AsNumber(EffectIndex)));
				}
			}
			for (int32 EffectIndex = 0; EffectIndex < Rule.EffectsToRemove.Num(); ++EffectIndex)
			{
				if (Rule.EffectsToRemove[EffectIndex] == nullptr)
				{
					OutErrors.Add(FText::Format(
						LOCTEXT("AbilityMechanicRemoveEffectNull", "Ability {0} 的 {1} #{2} EffectsToRemove #{3} 为空。"),
						FText::FromString(AbilityName), RuleSetName, FText::AsNumber(RuleIndex),
						FText::AsNumber(EffectIndex)));
				}
			}
		}
	};
	AddMechanicRuleErrors(AbilityCDO->SuccessfulCommitRules, FText::FromString(TEXT("SuccessfulCommitRules")));
	AddMechanicRuleErrors(AbilityCDO->SuccessfulEndRules, FText::FromString(TEXT("SuccessfulEndRules")));
	if (const UADGameplayAbility_AttackBase* AttackCDO = Cast<UADGameplayAbility_AttackBase>(AbilityCDO))
	{
		AddMechanicRuleErrors(AttackCDO->SuccessfulHitRules, FText::FromString(TEXT("SuccessfulHitRules")));
	}

	if (const UADGameplayAbility_Dodge* DodgeCDO = Cast<UADGameplayAbility_Dodge>(AbilityCDO);
		DodgeCDO != nullptr && DodgeCDO->GetClass()->ClassGeneratedBy != nullptr)
	{
		const UAnimMontage* DodgeMontages[] = {
			DodgeCDO->GetNormalForwardDodgeMontage(),
			DodgeCDO->GetNormalBackwardDodgeMontage(),
			DodgeCDO->GetPerfectForwardDodgeMontage(),
			DodgeCDO->GetPerfectBackwardDodgeMontage()
		};
		const FString ContextNames[] = {
			TEXT("Normal Forward Dodge"),
			TEXT("Normal Backward Dodge"),
			TEXT("Perfect Forward Dodge"),
			TEXT("Perfect Backward Dodge")
		};
		for (int32 MontageIndex = 0; MontageIndex < UE_ARRAY_COUNT(DodgeMontages); ++MontageIndex)
		{
			if (DodgeMontages[MontageIndex] == nullptr)
			{
				OutErrors.Add(FText::Format(
					LOCTEXT("DodgeMontageMissing", "Dodge Ability {0} 未配置 {1} Montage。"),
					FText::FromString(AbilityName), FText::FromString(ContextNames[MontageIndex])));
				continue;
			}
			AddDodgeMontageErrors(DodgeMontages[MontageIndex], AbilityName, ContextNames[MontageIndex], OutErrors);
		}
	}

	if (const UADGameplayAbility_Jump* JumpCDO = Cast<UADGameplayAbility_Jump>(AbilityCDO))
	{
		if (JumpCDO->GetJumpHeight() <= 0.0f)
		{
			OutErrors.Add(FText::Format(
				LOCTEXT("JumpHeightInvalid", "Jump Ability {0} 的 JumpHeight 必须大于 0。"),
				FText::FromString(AbilityName)));
		}

		const UAnimMontage* StandingMontage = JumpCDO->GetStandingJumpMontage();
		const UAnimMontage* ForwardMontage = JumpCDO->GetForwardJumpMontage();
		if (StandingMontage == nullptr || ForwardMontage == nullptr)
		{
			OutErrors.Add(FText::Format(
				LOCTEXT("JumpMontageMissing", "Jump Ability {0} 必须同时配置原地跳和前跳 Montage。"),
				FText::FromString(AbilityName)));
		}
		else if (StandingMontage == ForwardMontage)
		{
			OutErrors.Add(FText::Format(
				LOCTEXT("JumpMontagesIdentical", "Jump Ability {0} 的原地跳和前跳不能引用同一个 Montage。"),
				FText::FromString(AbilityName)));
		}
		AddRootMotionErrors(StandingMontage, AbilityName, TEXT("Standing Jump"), OutErrors);
		AddRootMotionErrors(ForwardMontage, AbilityName, TEXT("Forward Jump"), OutErrors);
	}

	if (const UADGameplayAbility_Sprint* SprintCDO = Cast<UADGameplayAbility_Sprint>(AbilityCDO))
	{
		if (SprintCDO->GetSprintEffectClass() == nullptr)
		{
			OutErrors.Add(FText::Format(
				LOCTEXT("SprintEffectClassMissing", "疾跑 Ability {0} 未配置 SprintEffectClass，激活时不会改变移动速度。"),
				FText::FromString(AbilityName)));
		}
		if (SprintCDO->GetSprintSpeedBonus() <= 0.0f)
		{
			OutErrors.Add(FText::Format(
				LOCTEXT("SprintSpeedBonusInvalid", "疾跑 Ability {0} 的 SprintSpeedBonus 必须大于 0。"),
				FText::FromString(AbilityName)));
		}
	}

	if (const UADGameplayAbility_StyleSwitch* StyleSwitchCDO = Cast<UADGameplayAbility_StyleSwitch>(AbilityCDO))
	{
		const TSubclassOf<UGameplayEffect> TargetStyleEffectClass = StyleSwitchCDO->GetTargetStyleEffectClass();
		if (TargetStyleEffectClass == nullptr)
		{
			OutErrors.Add(FText::Format(
				LOCTEXT("StyleSwitchEffectClassMissing", "形态切换 Ability {0} 未配置 TargetStyleEffectClass，激活时不会切换形态。"),
				FText::FromString(AbilityName)));
		}
		else if (TargetStyleEffectClass.Get() != UADGameplayEffect_CommonStyle::StaticClass()
			&& TargetStyleEffectClass.Get() != UADGameplayEffect_BurstStyle::StaticClass())
		{
			OutErrors.Add(FText::Format(
				LOCTEXT("StyleSwitchEffectClassInvalid", "形态切换 Ability {0} 的 TargetStyleEffectClass 必须是 CommonStyle 或 BurstStyle GE。"),
				FText::FromString(AbilityName)));
		}
	}

	const UADGameplayAbility_AerialAttackBase* AerialCDO = Cast<UADGameplayAbility_AerialAttackBase>(AbilityCDO);
	if (AerialCDO == nullptr)
	{
		return;
	}

	if (!AerialCDO->GetComboFamilyTag().IsValid())
	{
		OutErrors.Add(FText::Format(
			LOCTEXT("AerialComboFamilyMissing", "空中攻击 Ability {0} 必须配置 ComboFamilyTag。"),
			FText::FromString(AbilityName)));
	}

	const UADCombatActionData* ActionData = AerialCDO->ActionData;
	if (ActionData == nullptr || !ActionData->bAutoPlayMontage || ActionData->AttackMontage == nullptr)
	{
		OutErrors.Add(FText::Format(
			LOCTEXT("AerialMontageMissing", "空中攻击 Ability {0} 必须配置启用自动播放且包含 Montage 的 ActionData。"),
			FText::FromString(AbilityName)));
		return;
	}

	const UAnimMontage* Montage = ActionData->AttackMontage;
	AddRootMotionErrors(Montage, AbilityName, TEXT("Aerial Attack"), OutErrors);

	if (Cast<UADGameplayAbility_LandingAttack>(AbilityCDO) == nullptr)
	{
		const bool bHasDescentNotify = Montage->Notifies.ContainsByPredicate([](const FAnimNotifyEvent& NotifyEvent)
		{
			return Cast<UADAnimNotify_AerialDescent>(NotifyEvent.Notify) != nullptr;
		});
		if (!bHasDescentNotify)
		{
			OutErrors.Add(FText::Format(
				LOCTEXT("AerialDescentNotifyMissing", "普通空中攻击 Ability {0} 的 Montage {1} 缺少 AD Aerial Descent。"),
				FText::FromString(AbilityName), FText::FromString(GetNameSafe(Montage))));
		}
		return;
	}

	const UADGameplayAbility_LandingAttack* LandingCDO = CastChecked<UADGameplayAbility_LandingAttack>(AbilityCDO);
	const FName StartName = LandingCDO->GetStartSectionName();
	const FName LoopName = LandingCDO->GetLoopSectionName();
	const FName EndName = LandingCDO->GetEndSectionName();
	if (StartName.IsNone() || LoopName.IsNone() || EndName.IsNone()
		|| StartName == LoopName || StartName == EndName || LoopName == EndName)
	{
		OutErrors.Add(FText::Format(
			LOCTEXT("LandingAttackSectionNamesInvalid", "下落攻击 Ability {0} 的 Start、Loop、End Section 名必须有效且互不相同。"),
			FText::FromString(AbilityName)));
		return;
	}
	const int32 StartIndex = Montage->GetSectionIndex(StartName);
	const int32 LoopIndex = Montage->GetSectionIndex(LoopName);
	const int32 EndIndex = Montage->GetSectionIndex(EndName);
	if (StartIndex == INDEX_NONE || LoopIndex == INDEX_NONE || EndIndex == INDEX_NONE)
	{
		OutErrors.Add(FText::Format(
			LOCTEXT("LandingAttackSectionsMissing", "下落攻击 Ability {0} 的 Montage 缺少已配置的 Section：Start={1}、Loop={2}、End={3}。"),
			FText::FromString(AbilityName), FText::FromName(StartName), FText::FromName(LoopName), FText::FromName(EndName)));
		return;
	}

	if (Montage->CompositeSections[StartIndex].GetTime() >= Montage->CompositeSections[LoopIndex].GetTime()
		|| Montage->CompositeSections[LoopIndex].GetTime() >= Montage->CompositeSections[EndIndex].GetTime()
		|| Montage->CompositeSections[StartIndex].NextSectionName != LoopName
		|| Montage->CompositeSections[LoopIndex].NextSectionName != LoopName
		|| !Montage->CompositeSections[EndIndex].NextSectionName.IsNone())
	{
		OutErrors.Add(FText::Format(
			LOCTEXT("LandingAttackTopologyInvalid", "下落攻击 Ability {0} 的 Montage 必须按时间排列 {1}、{2}、{3}，配置 {1}→{2}、{2}→{2}，且 {3} 不回环。"),
			FText::FromString(AbilityName), FText::FromName(StartName), FText::FromName(LoopName), FText::FromName(EndName)));
	}

	int32 DescentNotifyCount = 0;
	bool bDescentNotifyOutsideStart = false;
	for (const FAnimNotifyEvent& NotifyEvent : Montage->Notifies)
	{
		if (Cast<UADAnimNotify_AerialDescent>(NotifyEvent.Notify) != nullptr)
		{
			++DescentNotifyCount;
			bDescentNotifyOutsideStart |= Montage->GetSectionIndexFromPosition(NotifyEvent.GetTriggerTime()) != StartIndex;
		}
	}
	if (DescentNotifyCount != 1 || bDescentNotifyOutsideStart)
	{
		OutErrors.Add(FText::Format(
			LOCTEXT("LandingAttackDescentNotifyInvalid", "下落攻击 Ability {0} 必须在配置的 Start Section {1} 内放置且只放置一个 AD Aerial Descent。"),
			FText::FromString(AbilityName), FText::FromName(StartName)));
	}

	bool bHasFinishedInEnd = false;
	bool bHasFinishedOutsideEnd = false;
	for (const FAnimNotifyEvent& NotifyEvent : Montage->Notifies)
	{
		if (Cast<UADAnimNotify_AttackFinished>(NotifyEvent.Notify) == nullptr)
		{
			continue;
		}
		const bool bInEnd = Montage->GetSectionIndexFromPosition(NotifyEvent.GetTriggerTime()) == EndIndex;
		bHasFinishedInEnd |= bInEnd;
		bHasFinishedOutsideEnd |= !bInEnd;
	}
	if (!bHasFinishedInEnd || bHasFinishedOutsideEnd)
	{
		OutErrors.Add(FText::Format(
			LOCTEXT("LandingAttackFinishedInvalid", "下落攻击 Ability {0} 的 AD Attack Finished 只能位于配置的 End Section {1}。"),
			FText::FromString(AbilityName), FText::FromName(EndName)));
	}
}

const AADPlayerCharacter* ResolveCombatPlayerCDO(UObject* Asset)
{
	const UBlueprint* Blueprint = Cast<UBlueprint>(Asset);
	const UClass* Class = Blueprint ? Blueprint->GeneratedClass.Get() : nullptr;
	const auto* Player = Class && Class->IsChildOf<AADPlayerCharacter>() && !Class->HasAnyClassFlags(CLASS_Abstract)
		? Cast<AADPlayerCharacter>(Class->GetDefaultObject()) : nullptr;
	// 不要求共享基蓝图预先指定角色内容，只验证已经装配玩家战斗树的角色。
	const auto* Definition = Player ? Player->GetCharacterDefinition() : nullptr;
	return Definition && Definition->CombatStateTree ? Player : nullptr;
}

const UADGameplayAbility* ResolveAbilityCDO(const UBlueprint* Blueprint)
{
	return Blueprint != nullptr && Blueprint->GeneratedClass != nullptr
		? Cast<UADGameplayAbility>(Blueprint->GeneratedClass->GetDefaultObject())
		: nullptr;
}
}

// ---------------------------------------------------------------------------
// UADAssetValidator_MotionWarpingAnimation
// ---------------------------------------------------------------------------

bool UADAssetValidator_MotionWarpingAnimation::CanValidateAsset_Implementation(
	const FAssetData& InAssetData,
	UObject* InAsset,
	FDataValidationContext& InContext) const
{
	return InAssetData.PackagePath.ToString().StartsWith(TEXT("/Game"))
		&& Cast<UAnimSequenceBase>(InAsset) != nullptr;
}

EDataValidationResult UADAssetValidator_MotionWarpingAnimation::ValidateLoadedAsset_Implementation(
	const FAssetData& InAssetData,
	UObject* InAsset,
	FDataValidationContext& Context)
{
	const UAnimSequenceBase* Animation = CastChecked<UAnimSequenceBase>(InAsset);
	bool bAnyError = false;
	const auto AddError = [this, InAsset, &bAnyError](const FText& Error)
	{
		bAnyError = true;
		AssetFails(InAsset, Error);
	};
	TArray<FText> CombatSequenceErrors;
	TArray<FADNotifyWindow> CombatSequenceWindows;
	TArray<FADNotifyWindow> CameraFrameWindows;

	for (const FAnimNotifyEvent& NotifyEvent : Animation->Notifies)
	{
		const UAnimNotifyState* NotifyState = NotifyEvent.NotifyStateClass;
		if (NotifyState == nullptr)
		{
			continue;
		}

		const FADNotifyWindow Window{NotifyEvent.GetTriggerTime(), NotifyEvent.GetEndTriggerTime()};
		if (Cast<UADAnimNotifyState_CombatSequence>(NotifyState) != nullptr)
		{
			AddCombatSequenceErrors(Animation, NotifyEvent, CombatSequenceErrors);
			for (const FADNotifyWindow& ExistingWindow : CombatSequenceWindows)
			{
				if (DoNotifyWindowsOverlap(Window, ExistingWindow))
				{
					CombatSequenceErrors.Add(FText::Format(
						LOCTEXT("CombatSequenceOverlap", "动画 {0} 存在重叠的 AD Combat Sequence 窗口。"),
						FText::FromString(GetNameSafe(Animation))));
				}
			}
			CombatSequenceWindows.Add(Window);
		}
		else if (Cast<UADAnimNotifyState_CameraFrame>(NotifyState) != nullptr)
		{
			CameraFrameWindows.Add(Window);
		}

		if (NotifyState->GetClass() == UAnimNotifyState_MotionWarping::StaticClass())
		{
			AddError(FText::Format(
				LOCTEXT("NativeMotionWarpingNotify", "动画 {0} 仍使用原生 MotionWarping 通知；请替换为 AD MotionWarping。"),
				FText::FromString(GetNameSafe(Animation))));
			continue;
		}

		const UADAnimNotifyState_MotionWarping* ADNotify = Cast<UADAnimNotifyState_MotionWarping>(NotifyState);
		if (ADNotify == nullptr)
		{
			continue;
		}
		if (ADNotify->RootMotionModifier == nullptr)
		{
			AddError(FText::Format(
				LOCTEXT("ADMotionWarpingModifierMissing", "动画 {0} 的 AD MotionWarping 缺少 RootMotionModifier。"),
				FText::FromString(GetNameSafe(Animation))));
			continue;
		}

		const URootMotionModifier_Warp* WarpModifier = Cast<URootMotionModifier_Warp>(ADNotify->RootMotionModifier);
		if (WarpModifier == nullptr || WarpModifier->WarpTargetName.IsNone())
		{
			AddError(FText::Format(
				LOCTEXT("ADMotionWarpingTargetInvalid", "动画 {0} 的 AD MotionWarping 必须使用具有有效 WarpTargetName 的 Warp Modifier。"),
				FText::FromString(GetNameSafe(Animation))));
			continue;
		}
	}

	for (const FADNotifyWindow& SequenceWindow : CombatSequenceWindows)
	{
		for (const FADNotifyWindow& CameraWindow : CameraFrameWindows)
		{
			if (DoNotifyWindowsOverlap(SequenceWindow, CameraWindow))
			{
				CombatSequenceErrors.Add(FText::Format(
					LOCTEXT("CombatSequenceCameraFrameOverlap", "动画 {0} 的 AD Combat Sequence 与 AD Camera Frame 窗口重叠。"),
					FText::FromString(GetNameSafe(Animation))));
			}
		}
	}
	for (const FText& Error : CombatSequenceErrors)
	{
		AddError(Error);
	}

	if (!bAnyError)
	{
		AssetPasses(InAsset);
	}
	return bAnyError ? EDataValidationResult::Invalid : EDataValidationResult::Valid;
}

// ---------------------------------------------------------------------------
// UADAssetValidator_HitDetectionProfile
// ---------------------------------------------------------------------------

bool UADAssetValidator_HitDetectionProfile::CanValidateAsset_Implementation(
	const FAssetData& InAssetData,
	UObject* InAsset,
	FDataValidationContext& InContext) const
{
	return Cast<UADHitDetectionProfile>(InAsset) != nullptr;
}

EDataValidationResult UADAssetValidator_HitDetectionProfile::ValidateLoadedAsset_Implementation(
	const FAssetData& InAssetData,
	UObject* InAsset,
	FDataValidationContext& Context)
{
	const UADHitDetectionProfile* Profile = CastChecked<UADHitDetectionProfile>(InAsset);
	bool bAnyError = false;
	const auto AddError = [this, InAsset, &bAnyError](const FText& Error)
	{
		bAnyError = true;
		AssetFails(InAsset, Error);
	};

	if (!Profile->HitEventTag.IsValid())
	{
		AddError(LOCTEXT("HitProfileEventTagMissing", "Hit Detection Profile 缺少 HitEventTag。"));
	}
	if (!FMath::IsFinite(Profile->MaxPathError) || Profile->MaxPathError < 1.0f
		|| Profile->MaxSubstepsPerFrame < 1 || Profile->MaxSubstepsPerFrame > UADHitDetectionProfile::HardMaxSubsteps)
	{
		AddError(LOCTEXT("HitProfileSamplingInvalid", "Hit Detection Profile 的 MaxPathError 必须为有限值且至少为 1 cm，MaxSubstepsPerFrame 必须在 1..64。"));
	}
	if (Profile->TargetReaction.bLaunchTarget
		&& (Profile->TargetReaction.LaunchVelocity.ContainsNaN()
			|| !FMath::IsFinite(Profile->TargetReaction.LaunchVelocity.X)
			|| !FMath::IsFinite(Profile->TargetReaction.LaunchVelocity.Y)
			|| !FMath::IsFinite(Profile->TargetReaction.LaunchVelocity.Z)
			|| Profile->TargetReaction.LaunchVelocity.Z <= 0.0f))
	{
		AddError(LOCTEXT("HitProfileLaunchVelocityInvalid", "启用挑飞时 LaunchVelocity 必须是有限数值，且 Up(Z) 必须大于 0。"));
	}

	if (Profile->Mode == EADHitDetectionMode::WindowBoundProjectile)
	{
		if (Profile->ProjectileClass == nullptr || !Profile->ProjectileClass->IsChildOf(AADCombatProjectile::StaticClass()))
		{
			AddError(LOCTEXT("HitProfileProjectileMissing", "投射物模式必须配置 AADCombatProjectile 派生类。"));
		}
	}
	else
	{
		if (Profile->Volumes.IsEmpty())
		{
			AddError(LOCTEXT("HitProfileVolumesEmpty", "体积模式必须至少配置一个命中体积。"));
		}

		for (int32 VolumeIndex = 0; VolumeIndex < Profile->Volumes.Num(); ++VolumeIndex)
		{
			const FADHitVolumeDefinition& Volume = Profile->Volumes[VolumeIndex];
			const FText IndexText = FText::AsNumber(VolumeIndex);
			if (Volume.AnchorMode == EADHitAnchorMode::MeshBoneOrSocketFollow && Volume.AnchorName.IsNone())
			{
				AddError(FText::Format(LOCTEXT("HitProfileAnchorMissing", "命中体积 #{0} 的 Mesh 锚点为空。"), IndexText));
			}
			if (Volume.AnchorMode == EADHitAnchorMode::MeshSegmentFollow)
			{
				if (Volume.Shape != EADHitVolumeShape::Box || Volume.AnchorName.IsNone() || Volume.SecondaryAnchorName.IsNone())
				{
					AddError(FText::Format(
						LOCTEXT("HitProfileSegmentInvalid", "命中体积 #{0} 的 MeshSegment 必须使用 Box 且配置两个锚点。"),
						IndexText));
				}
			}

			const bool bShapeSizeValid =
				(Volume.Shape == EADHitVolumeShape::Sphere && Volume.SphereRadius > 0.0f)
				|| (Volume.Shape == EADHitVolumeShape::Capsule && Volume.CapsuleRadius > 0.0f
					&& Volume.CapsuleHalfHeight >= Volume.CapsuleRadius)
				|| (Volume.Shape == EADHitVolumeShape::Box && IsPositiveBoxExtent(Volume.BoxHalfExtent));
			if (!bShapeSizeValid)
			{
				AddError(FText::Format(LOCTEXT("HitProfileShapeSizeInvalid", "命中体积 #{0} 的形状尺寸无效。"), IndexText));
			}
		}
	}

	// 飞雪角色目录下的命中 Profile 必须配置命中强度，否则命中音无法选择事件。
	if (Profile->ImpactStrength == EADCombatImpactStrength::None
		&& InAssetData.PackagePath.ToString().StartsWith(TEXT("/Game/ActionDemo/Characters/Feixue/")))
	{
		AddError(LOCTEXT("HitProfileImpactStrengthMissing", "飞雪攻击所用 HitProfile 不允许 ImpactStrength=None；请按命中表现配置 Light/Medium/Heavy/Burst。"));
	}

	if (!bAnyError)
	{
		AssetPasses(InAsset);
	}
	return bAnyError ? EDataValidationResult::Invalid : EDataValidationResult::Valid;
}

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
 const bool bEnemyMelee = InAsset->GetPathName().StartsWith(TEXT("/Game/ActionDemo/Enemies/"));
 if ((bEnemyMelee || ActionData->AttackPredictionData) && (!ActionData->AttackPredictionData || !ActionData->AttackPredictionData->IsCurrent()))
 {
  bAnyError = true;
  AssetFails(InAsset, LOCTEXT("InvalidAttackPrediction", "敌人近战动作缺少有效预测缓存；请重新生成轨迹。"));
 }

	if (ActionData->bUpdateLockOnWarpTargetOnCommit
		&& ActionData->bAcquireNearbyTargetForWarping
		&& ActionData->NearbyTargetWarpingRadius <= 0.0f)
	{
		bAnyError = true;
		AssetFails(InAsset, LOCTEXT("InvalidNearbyTargetWarpingRadius", "启用自由镜头攻击自动选敌时，NearbyTargetWarpingRadius 必须大于 0。"));
	}

	if (ActionData->AttackMontage != nullptr && ActionData->bAutoPlayMontage)
	{
		const UAnimMontage* Montage = ActionData->AttackMontage;
		int32 FinishCount = 0;
		float FirstFinish = TNumericLimits<float>::Max();
		float LastSequenceEnd = 0.0f;
		bool bHasInvalidHitDetectionNotify = false;
		for (const FAnimNotifyEvent& NotifyEvent : Montage->Notifies)
		{
			if (Cast<UADAnimNotify_AttackFinished>(NotifyEvent.Notify) != nullptr)
			{
				++FinishCount;
				FirstFinish = FMath::Min(FirstFinish, NotifyEvent.GetTriggerTime());
			}
			if (Cast<UADAnimNotifyState_CombatSequence>(NotifyEvent.NotifyStateClass))
			{
				LastSequenceEnd = FMath::Max(LastSequenceEnd, NotifyEvent.GetEndTriggerTime());
			}
			if (const UADAnimNotifyState_HitDetection* HitNotify = Cast<UADAnimNotifyState_HitDetection>(NotifyEvent.NotifyStateClass))
			{
				bHasInvalidHitDetectionNotify |= HitNotify->HitProfile == nullptr;
			}
		}

		if (FinishCount == 0)
		{
			bAnyError = true;
			AssetFails(InAsset, FText::Format(
				LOCTEXT("MissingAttackFinished", "攻击 Montage {0} 缺少 AD Attack Finished 通知：攻击 Ability 将永久占用动作所有权，直到被取消。"),
				FText::FromString(GetNameSafe(ActionData->AttackMontage))));
		}
		else if (LastSequenceEnd > 0.0f && (FinishCount != 1 || FirstFinish <= LastSequenceEnd))
		{
			bAnyError = true;
			AssetFails(InAsset, FText::Format(
				LOCTEXT("CombatSequenceFinishOrder", "攻击 Montage {0} 的 AD Combat Sequence 结束后应有唯一的 AD Attack Finished，避免特写期间提前结束动作。"),
				FText::FromString(GetNameSafe(Montage))));
		}
		if (bHasInvalidHitDetectionNotify)
		{
			bAnyError = true;
			AssetFails(InAsset, FText::Format(
				LOCTEXT("MissingHitDetectionProfile", "攻击 Montage {0} 的 AD Hit Detection 通知缺少 HitProfile。"),
				FText::FromString(GetNameSafe(Montage))));
		}

	}

	// Montage 内音频 Notify 引用的 EventId 必须存在于共享音频 Profile，防止运行时静默丢音。
	if (ActionData->AttackMontage != nullptr && ActionData->CombatAudioProfile != nullptr)
	{
		for (const FAnimNotifyEvent& NotifyEvent : ActionData->AttackMontage->Notifies)
		{
			const UADAnimNotify_CombatAudio* AudioNotify = Cast<UADAnimNotify_CombatAudio>(NotifyEvent.Notify);
			if (AudioNotify != nullptr && !ActionData->CombatAudioProfile->ContainsEvent(AudioNotify->EventId))
			{
				bAnyError = true;
				AssetFails(InAsset, FText::Format(
					LOCTEXT("UnknownCombatAudioEvent", "攻击 Montage {0} 的音频事件 '{1}' 不在 CombatAudioProfile {2} 中。"),
					FText::FromString(GetNameSafe(ActionData->AttackMontage)),
					FText::FromName(AudioNotify->EventId),
					FText::FromString(GetNameSafe(ActionData->CombatAudioProfile))));
			}
		}
	}

	// VFX Notify 只声明 EventId；Profile 同时约束事件是否为瞬态或窗口，避免运行时静默跳过。
	if (ActionData->AttackMontage != nullptr)
	{
		for (const FAnimNotifyEvent& NotifyEvent : ActionData->AttackMontage->Notifies)
		{
			FName EventId;
			EADCombatVFXEventKind ExpectedKind = EADCombatVFXEventKind::Burst;
			if (const UADAnimNotify_CombatVFX* Notify = Cast<UADAnimNotify_CombatVFX>(NotifyEvent.Notify)) EventId = Notify->EventId;
			else if (const UADAnimNotifyState_CombatVFX* WindowNotify = Cast<UADAnimNotifyState_CombatVFX>(NotifyEvent.NotifyStateClass)) { EventId = WindowNotify->EventId; ExpectedKind = EADCombatVFXEventKind::Window; }
			else continue;
			const FADCombatVFXEvent* Event = ActionData->CombatVFXProfile ? ActionData->CombatVFXProfile->FindEvent(EventId) : nullptr;
			if (Event == nullptr || Event->EventKind != ExpectedKind)
			{
				bAnyError = true;
				AssetFails(InAsset, FText::Format(LOCTEXT("InvalidCombatVFXEvent", "攻击 Montage {0} 的 VFX 事件 '{1}' 在 CombatVFXProfile 中缺失或类型不匹配。"), FText::FromString(GetNameSafe(ActionData->AttackMontage)), FText::FromName(EventId)));
			}
		}
	}

	const bool bHasNoCancelReason = !ActionData->NoCancelReason.TrimStartAndEnd().IsEmpty();
	if (ActionData->CancelRules.IsEmpty() && !bHasNoCancelReason)
	{
		AssetWarning(InAsset, LOCTEXT("NoCancelRules", "未配置任何取消规则，若有意拒绝所有普通取消，请填写 NoCancelReason。"));
	}
	else if (!ActionData->CancelRules.IsEmpty() && bHasNoCancelReason)
	{
		bAnyError = true;
		AssetFails(InAsset, LOCTEXT("ConflictingCancelIntent", "已声明不允许普通取消，不能同时配置 CancelRules。"));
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

		FString ConditionError;
		if (!Rule.OwnerConditions.HasValidConfiguration(&ConditionError))
		{
			bAnyError = true;
			AssetFails(InAsset, FText::Format(
				LOCTEXT("InvalidCancelRuleOwnerConditions", "取消规则 #{0} 的 OwnerConditions 无效：{1}"),
				FText::AsNumber(RuleIndex), FText::FromString(ConditionError)));
		}

		if (Rule.MaxActionElapsedTime >= 0.0f && Rule.MaxActionElapsedTime < Rule.MinActionElapsedTime)
		{
			bAnyError = true;
			AssetFails(InAsset, FText::Format(
				LOCTEXT("InvalidCancelRuleTimeRange", "取消规则 #{0} 的 MaxActionElapsedTime 小于 MinActionElapsedTime。"),
				FText::AsNumber(RuleIndex)));
		}

		const FGameplayTag InputRoot = FGameplayTag::RequestGameplayTag(TEXT("Input"), false);
		const FGameplayTag AbilityRoot = FGameplayTag::RequestGameplayTag(TEXT("Ability"), false);
		const FGameplayTag WindowRoot = FGameplayTag::RequestGameplayTag(TEXT("Window"), false);
		if (Rule.InputTag.IsValid() && (!InputRoot.IsValid() || !Rule.InputTag.MatchesTag(InputRoot)))
		{
			bAnyError = true;
			AssetFails(InAsset, FText::Format(
				LOCTEXT("InvalidCancelRuleInputNamespace", "取消规则 #{0} 的 InputTag 必须属于 Input.*。"),
				FText::AsNumber(RuleIndex)));
		}
		if (Rule.TargetAbilityTag.IsValid() && (!AbilityRoot.IsValid() || !Rule.TargetAbilityTag.MatchesTag(AbilityRoot)))
		{
			bAnyError = true;
			AssetFails(InAsset, FText::Format(
				LOCTEXT("InvalidCancelRuleAbilityNamespace", "取消规则 #{0} 的 TargetAbilityTag 必须属于 Ability.*。"),
				FText::AsNumber(RuleIndex)));
		}
		if (Rule.bRequiresWindow && (!Rule.RequiredWindowTag.IsValid()
			|| !WindowRoot.IsValid() || !Rule.RequiredWindowTag.MatchesTag(WindowRoot)))
		{
			bAnyError = true;
			AssetFails(InAsset, FText::Format(
				LOCTEXT("InvalidCancelRuleWindowNamespace", "取消规则 #{0} 启用了窗口要求，但 RequiredWindowTag 不属于 Window.*。"),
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
	TSet<const UInputAction*> SeenInputActions;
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

		if (SeenInputActions.Contains(Binding.InputAction))
		{
			bAnyError = true;
			AssetFails(InAsset, FText::Format(
				LOCTEXT("DuplicateInputAction", "InputAction {0} 被重复绑定；Controller 按资产查找时只能确定一条配置。"),
				FText::FromString(GetNameSafe(Binding.InputAction.Get()))));
		}
		SeenInputActions.Add(Binding.InputAction);

		if (Binding.bCancelAbilityOnRelease && Binding.DispatchMode != EADInputDispatchMode::DirectAbility)
		{
			bAnyError = true;
			AssetFails(InAsset, FText::Format(
				LOCTEXT("BufferedReleaseCancelInvalid", "输入绑定 #{0} 仅 DirectAbility 可以启用 bCancelAbilityOnRelease。"),
				FText::AsNumber(BindingIndex)));
		}

		if (Binding.DispatchMode == EADInputDispatchMode::BufferedStateTree
			&& Binding.TriggerEvent == ETriggerEvent::Triggered && !Binding.bTrackHeldInput)
		{
			const bool bHasOneShotHold = Binding.InputAction->Triggers.ContainsByPredicate(
				[](const UInputTrigger* Trigger)
				{
					const UInputTriggerHold* Hold = Cast<UInputTriggerHold>(Trigger);
					return Hold != nullptr && Hold->bIsOneShot;
				});
			if (!bHasOneShotHold)
			{
				bAnyError = true;
				AssetFails(InAsset, FText::Format(
					LOCTEXT("ContinuousBufferedTriggered", "输入绑定 #{0} 使用 BufferedStateTree + Triggered，但 InputAction 没有 OneShot Hold，会每帧刷新预输入。"),
					FText::AsNumber(BindingIndex)));
			}
		}
		if (Binding.bTrackHeldInput)
		{
			const bool bHasHold = Binding.InputAction->Triggers.ContainsByPredicate([](const UInputTrigger* T) { return Cast<UInputTriggerHold>(T) != nullptr; });
			const bool bHasOneShot = Binding.InputAction->Triggers.ContainsByPredicate([](const UInputTrigger* T)
			{
				const auto* Hold = Cast<UInputTriggerHold>(T); return Hold && Hold->bIsOneShot;
			});
			if (bHasOneShot || (bHasHold && Binding.TriggerEvent != ETriggerEvent::Triggered))
			{
				bAnyError = true;
				AssetFails(InAsset, FText::Format(LOCTEXT("HeldInputTriggerInvalid", "输入绑定 #{0} 跟踪 Hold 按住时必须使用 Triggered 和非 OneShot Hold；Started 绕过门槛，OneShot 会提前发出 Completed。"), FText::AsNumber(BindingIndex)));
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
// UADAssetValidator_PlayerCombatStateTree
// ---------------------------------------------------------------------------

bool UADAssetValidator_PlayerCombatStateTree::CanValidateAsset_Implementation(
	const FAssetData& InAssetData,
	UObject* InAsset,
	FDataValidationContext& InContext) const
{
	return Cast<UStateTree>(InAsset) != nullptr && InAsset->GetPathName().StartsWith(TEXT("/Game/ActionDemo/Characters/"));
}

EDataValidationResult UADAssetValidator_PlayerCombatStateTree::ValidateLoadedAsset_Implementation(
	const FAssetData& InAssetData,
	UObject* InAsset,
	FDataValidationContext& Context)
{
	UStateTree* StateTree = CastChecked<UStateTree>(InAsset);
	const FGameplayTag InputRoot = FGameplayTag::RequestGameplayTag(TEXT("Input"), false);
	TSet<const UADStateTreeTask_PlayCombatAbility*> ValidatedTasks;
	bool bAnyError = false;

	auto ValidateTask = [this, InAsset, &bAnyError, &ValidatedTasks](
		const UADStateTreeTask_PlayCombatAbility* Task,
		const TSet<FGameplayTag>& RoutedInputTags)
	{
		if (Task == nullptr || ValidatedTasks.Contains(Task))
		{
			return;
		}
		ValidatedTasks.Add(Task);
		if (!Task->GetActionTag().IsValid())
		{
			bAnyError = true;
			AssetFails(InAsset, FText::Format(
				LOCTEXT("PlayerCombatTaskMissingAction", "玩家战斗任务 {0} 缺少 ActionTag，无法启动已授予的动作。"),
				FText::FromString(Task->GetName())));
			return;
		}
		if (!Task->GetConsumedInputTag().IsValid())
		{
			bAnyError = true;
			AssetFails(InAsset, FText::Format(
				LOCTEXT("PlayerCombatTaskMissingConsumedInput", "玩家战斗任务 {0} 配置了 ActionTag {1}，但缺少 ConsumedInputTag，无法事务化消费预输入。"),
				FText::FromString(Task->GetName()), FText::FromName(Task->GetActionTag().GetTagName())));
			return;
		}

		if (Task->GetConsumedInputTag().IsValid() && RoutedInputTags.Num() > 0
			&& !RoutedInputTags.Contains(Task->GetConsumedInputTag()))
		{
			TArray<FString> RoutedNames;
			for (const FGameplayTag& RoutedTag : RoutedInputTags)
			{
				RoutedNames.Add(RoutedTag.ToString());
			}
			bAnyError = true;
			AssetFails(InAsset, FText::Format(
				LOCTEXT("PlayerCombatTaskConsumedInputMismatch", "玩家战斗任务 {0} 的 ConsumedInputTag={1} 与同状态缓冲事件/条件 [{2}] 不匹配。"),
				FText::FromString(Task->GetName()), FText::FromName(Task->GetConsumedInputTag().GetTagName()),
				FText::FromString(FString::Join(RoutedNames, TEXT(", ")))));
		}
	};

	if (const UStateTreeEditorData* EditorData = Cast<UStateTreeEditorData>(StateTree->EditorData))
	{
		EditorData->VisitHierarchy([&](UStateTreeState& State, UStateTreeState* ParentState)
		{
			TSet<FGameplayTag> RoutedInputTags;
			if (State.bHasRequiredEventToEnter && State.RequiredEventToEnter.Tag.IsValid()
				&& InputRoot.IsValid() && State.RequiredEventToEnter.Tag.MatchesTag(InputRoot))
			{
				RoutedInputTags.Add(State.RequiredEventToEnter.Tag);
			}
			for (const FStateTreeEditorNode& ConditionNode : State.EnterConditions)
			{
				const UADStateTreeCondition_BufferedInputMatchesTag* Condition =
					Cast<UADStateTreeCondition_BufferedInputMatchesTag>(ConditionNode.InstanceObject);
				if (Condition != nullptr && Condition->GetExpectedInputTag().IsValid())
				{
					RoutedInputTags.Add(Condition->GetExpectedInputTag());
				}
			}
			for (const FStateTreeEditorNode& TaskNode : State.Tasks)
			{
				ValidateTask(Cast<UADStateTreeTask_PlayCombatAbility>(TaskNode.InstanceObject), RoutedInputTags);
			}
			ValidateTask(Cast<UADStateTreeTask_PlayCombatAbility>(State.SingleTask.InstanceObject), RoutedInputTags);
			return EStateTreeVisitor::Continue;
		});
	}

	// 兼容瞬态测试对象，也兜底检查未被编辑器层级访问到的 Blueprint Task 实例。
	TArray<UObject*> Subobjects;
	GetObjectsWithOuter(StateTree, Subobjects, EGetObjectsFlags::IncludeNestedObjects);
	for (const UObject* Subobject : Subobjects)
	{
		const UADStateTreeTask_PlayCombatAbility* Task = Cast<UADStateTreeTask_PlayCombatAbility>(Subobject);
		ValidateTask(Task, TSet<FGameplayTag>());
	}

	if (!bAnyError)
	{
		AssetPasses(InAsset);
	}
	return bAnyError ? EDataValidationResult::Invalid : EDataValidationResult::Valid;
}

// ---------------------------------------------------------------------------
// UADAssetValidator_PlayerCharacterBlueprint
// ---------------------------------------------------------------------------

bool UADAssetValidator_PlayerCharacterBlueprint::CanValidateAsset_Implementation(
	const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& InContext) const
{
	return ResolveCombatPlayerCDO(InAsset) != nullptr;
}

EDataValidationResult UADAssetValidator_PlayerCharacterBlueprint::ValidateLoadedAsset_Implementation(
	const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& Context)
{
	const auto* Player = ResolveCombatPlayerCDO(InAsset);
	if (!Player)
	{
		return EDataValidationResult::NotValidated;
	}
	auto* Mesh = Player->GetMesh();
	if (!Mesh || !Mesh->GetSkeletalMeshAsset() || Mesh->GetAnimationMode() != EAnimationMode::AnimationBlueprint || !Mesh->GetAnimClass())
	{
		AssetFails(InAsset, LOCTEXT("PlayerMissingCombatAnimation", "已配置战斗树的玩家主 Mesh 缺少骨骼网格或可用的动画蓝图，无法播放动作 Montage。"));
		return EDataValidationResult::Invalid;
	}
	AssetPasses(InAsset);
	return EDataValidationResult::Valid;
}

bool UADAssetValidator_GameplayAbilityBlueprint::CanValidateAsset_Implementation(
	const FAssetData& InAssetData,
	UObject* InAsset,
	FDataValidationContext& InContext) const
{
	return ResolveAbilityCDO(Cast<UBlueprint>(InAsset)) != nullptr;
}

EDataValidationResult UADAssetValidator_GameplayAbilityBlueprint::ValidateLoadedAsset_Implementation(
	const FAssetData& InAssetData,
	UObject* InAsset,
	FDataValidationContext& Context)
{
	const UADGameplayAbility* AbilityCDO = ResolveAbilityCDO(Cast<UBlueprint>(InAsset));
	if (AbilityCDO == nullptr)
	{
		return EDataValidationResult::NotValidated;
	}

	TArray<FText> Errors;
	AddAbilityConfigurationErrors(AbilityCDO, Errors);
	for (const FText& Error : Errors)
	{
		AssetFails(InAsset, Error);
	}
	if (Errors.IsEmpty())
	{
		AssetPasses(InAsset);
	}
	return Errors.IsEmpty() ? EDataValidationResult::Valid : EDataValidationResult::Invalid;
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


				TArray<FText> AbilityErrors;
				AddAbilityConfigurationErrors(AbilityCDO, AbilityErrors);
				for (const FText& Error : AbilityErrors)
				{
					bAnyError = true;
					AssetFails(InAsset, Error);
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

	if (!bAnyError)
	{
		AssetPasses(InAsset);
	}

	return bAnyError ? EDataValidationResult::Invalid : EDataValidationResult::Valid;
}

bool UADAssetValidator_CombatUIConfig::CanValidateAsset_Implementation(
	const FAssetData& InAssetData,
	UObject* InAsset,
	FDataValidationContext& InContext) const
{
	return InAsset != nullptr && InAsset->IsA<UADCombatUIConfigData>();
}

EDataValidationResult UADAssetValidator_CombatUIConfig::ValidateLoadedAsset_Implementation(
	const FAssetData& InAssetData,
	UObject* InAsset,
	FDataValidationContext& Context)
{
	const UADCombatUIConfigData* Config = CastChecked<UADCombatUIConfigData>(InAsset);
	bool bAnyError = false;
	TSet<FName> AttributeViewIds;
	for (int32 Index = 0; Index < Config->Attributes.Num(); ++Index)
	{
		const FADUIAttributeBinding& Binding = Config->Attributes[Index];
		bool bDuplicateViewId = false;
		if (!Binding.ViewId.IsNone())
		{
			AttributeViewIds.Add(Binding.ViewId, &bDuplicateViewId);
		}
		if (Binding.ViewId.IsNone() || bDuplicateViewId || Binding.DisplayName.IsEmpty()
			|| !Binding.CurrentAttribute.IsValid() || !Binding.MaxAttribute.IsValid()
			|| Binding.CurrentAttribute == Binding.MaxAttribute)
		{
			bAnyError = true;
			AssetFails(InAsset, FText::Format(
				LOCTEXT("InvalidUIAttributeBinding", "Attributes #{0} 必须具有唯一 ViewId、非空名称以及不同且有效的 Current/Max Attribute。"),
				FText::AsNumber(Index)));
		}
	}

	TSet<FName> AbilityViewIds;
	TSet<FGameplayTag> AbilityActionTags;
	for (int32 Index = 0; Index < Config->Abilities.Num(); ++Index)
	{
		const FADUIAbilityBinding& Binding = Config->Abilities[Index];
		bool bDuplicateViewId = false;
		bool bDuplicateActionTag = false;
		if (!Binding.ViewId.IsNone())
		{
			AbilityViewIds.Add(Binding.ViewId, &bDuplicateViewId);
		}
		if (Binding.ActionTag.IsValid())
		{
			AbilityActionTags.Add(Binding.ActionTag, &bDuplicateActionTag);
		}
		if (Binding.ViewId.IsNone() || bDuplicateViewId || Binding.DisplayName.IsEmpty()
			|| !Binding.ActionTag.IsValid() || bDuplicateActionTag)
		{
			bAnyError = true;
			AssetFails(InAsset, FText::Format(
				LOCTEXT("InvalidUIAbilityBinding", "Abilities #{0} 必须具有唯一 ViewId、非空名称以及唯一且有效的 ActionTag。"),
				FText::AsNumber(Index)));
		}
	}

	if (!bAnyError)
	{
		AssetPasses(InAsset);
	}
	return bAnyError ? EDataValidationResult::Invalid : EDataValidationResult::Valid;
}

bool UADAssetValidator_EnemyHitReactionConfig::CanValidateAsset_Implementation(
	const FAssetData& InAssetData,
	UObject* InAsset,
	FDataValidationContext& InContext) const
{
	return InAsset != nullptr && InAsset->IsA<UADEnemyHitReactionConfigData>();
}

EDataValidationResult UADAssetValidator_EnemyHitReactionConfig::ValidateLoadedAsset_Implementation(
	const FAssetData& InAssetData,
	UObject* InAsset,
	FDataValidationContext& Context)
{
	const UADEnemyHitReactionConfigData* Config = CastChecked<UADEnemyHitReactionConfigData>(InAsset);
	bool bAnyError = false;
	struct FSectionContract
	{
		FName Section;
		FName ExpectedNext;
		bool bSingleFrameHold;
	};
	const FSectionContract AirContracts[] = {
		{ Config->AirHitSection, NAME_None, false },
		{ Config->AirHoldSection, Config->AirHoldSection, true },
		{ Config->LandingDownSection, Config->DownHoldSection, false },
		{ Config->DownHoldSection, Config->DownHoldSection, true },
		{ Config->AirGetUpSection, NAME_None, false },
	};
	const FSectionContract GroundContracts[] = {
		{ Config->GroundHitSection, NAME_None, false },
		{ Config->LandingDownSection, Config->DownHoldSection, false },
		{ Config->DownHoldSection, Config->DownHoldSection, true },
		{ Config->GroundGetUpSection, NAME_None, false },
	};

	auto ValidateMontage = [&](const UAnimMontage* Montage, const FSectionContract* Contracts, const int32 ContractCount, const FText& MissingText)
	{
		if (Montage == nullptr)
		{
			bAnyError = true;
			AssetFails(InAsset, MissingText);
			return;
		}
		const FSlotAnimationTrack* FullBodyTrack = Montage->SlotAnimTracks.FindByPredicate([](const FSlotAnimationTrack& Track)
		{
			return Track.SlotName == TEXT("FullBodySlot");
		});
		if (FullBodyTrack == nullptr || Montage->bEnableAutoBlendOut || Montage->GetSkeleton() == nullptr)
		{
			bAnyError = true;
			AssetFails(InAsset, FText::Format(
				LOCTEXT("InvalidEnemyReactionMontageBase", "{0} 必须绑定 Skeleton、使用 FullBodySlot，并关闭 Auto Blend Out。"),
				FText::FromString(GetNameSafe(Montage))));
		}

		TSet<FName> UniqueSections;
		for (int32 Index = 0; Index < ContractCount; ++Index)
		{
			const FSectionContract& Contract = Contracts[Index];
			const int32 SectionIndex = Montage->GetSectionIndex(Contract.Section);
			if (Contract.Section.IsNone() || UniqueSections.Contains(Contract.Section) || SectionIndex == INDEX_NONE)
			{
				bAnyError = true;
				AssetFails(InAsset, FText::Format(
					LOCTEXT("InvalidEnemyReactionSection", "{0} 的 Section 为空、重复或不存在：{1}。"),
					FText::FromString(GetNameSafe(Montage)), FText::FromName(Contract.Section)));
				continue;
			}
			UniqueSections.Add(Contract.Section);
			const FCompositeSection& Section = Montage->CompositeSections[SectionIndex];
			if (Section.NextSectionName != Contract.ExpectedNext)
			{
				bAnyError = true;
				AssetFails(InAsset, FText::Format(
					LOCTEXT("InvalidEnemyReactionSectionTopology", "{0}.{1} 的 Next Section 拓扑无效。"),
					FText::FromString(GetNameSafe(Montage)), FText::FromName(Contract.Section)));
			}
			const FAnimSegment* Segment = FullBodyTrack != nullptr
				? FullBodyTrack->AnimTrack.GetSegmentAtTime(Section.GetTime() + KINDA_SMALL_NUMBER)
				: nullptr;
			const UAnimSequenceBase* Animation = Segment != nullptr ? Segment->GetAnimReference() : nullptr;
			if (Animation == nullptr || Animation->GetSkeleton() != Montage->GetSkeleton())
			{
				bAnyError = true;
				AssetFails(InAsset, FText::Format(
					LOCTEXT("EnemyReactionSectionSkeletonMismatch", "{0}.{1} 缺少动画或 Skeleton 不兼容。"),
					FText::FromString(GetNameSafe(Montage)), FText::FromName(Contract.Section)));
			}
			if (Contract.bSingleFrameHold)
			{
				const UAnimSequence* Sequence = Cast<UAnimSequence>(Animation);
				if (Sequence == nullptr || Sequence->GetDataModel() == nullptr
					|| Sequence->GetDataModel()->GetNumberOfKeys() > 2
					|| !Sequence->bForceRootLock)
				{
					bAnyError = true;
					AssetFails(InAsset, FText::Format(
						LOCTEXT("InvalidEnemyReactionHoldPose", "{0}.{1} 必须使用至多两枚关键帧且启用 Force Root Lock 的稳定 Hold 序列。"),
						FText::FromString(GetNameSafe(Montage)), FText::FromName(Contract.Section)));
				}
			}
		}
	};

	ValidateMontage(Config->AirReactionMontage, AirContracts, UE_ARRAY_COUNT(AirContracts),
		LOCTEXT("MissingEnemyAirReactionMontage", "敌人受击配置缺少 AirReactionMontage。"));
	ValidateMontage(Config->GroundReactionMontage, GroundContracts, UE_ARRAY_COUNT(GroundContracts),
		LOCTEXT("MissingEnemyGroundReactionMontage", "敌人受击配置缺少 GroundReactionMontage。"));
	if (Config->AirReactionMontage != nullptr && Config->GroundReactionMontage != nullptr
		&& Config->AirReactionMontage->GetSkeleton() != Config->GroundReactionMontage->GetSkeleton())
	{
		bAnyError = true;
		AssetFails(InAsset, LOCTEXT("EnemyReactionMontageSkeletonMismatch", "Air/Ground 受击 Montage 必须使用同一 Skeleton。"));
	}

	if (!bAnyError)
	{
		AssetPasses(InAsset);
	}
	return bAnyError ? EDataValidationResult::Invalid : EDataValidationResult::Valid;
}

// ---------------------------------------------------------------------------
// UADAssetValidator_CombatAudioProfile
// ---------------------------------------------------------------------------

bool UADAssetValidator_CombatAudioProfile::CanValidateAsset_Implementation(
	const FAssetData& InAssetData,
	UObject* InAsset,
	FDataValidationContext& InContext) const
{
	return Cast<UADCombatAudioProfile>(InAsset) != nullptr;
}

EDataValidationResult UADAssetValidator_CombatAudioProfile::ValidateLoadedAsset_Implementation(
	const FAssetData& InAssetData,
	UObject* InAsset,
	FDataValidationContext& Context)
{
	const UADCombatAudioProfile* Profile = CastChecked<UADCombatAudioProfile>(InAsset);
	bool bAnyError = false;
	const auto AddError = [this, InAsset, &bAnyError](const FText& Error)
	{
		bAnyError = true;
		AssetFails(InAsset, Error);
	};

	TSet<FName> SeenEventIds;
	for (int32 EventIndex = 0; EventIndex < Profile->Events.Num(); ++EventIndex)
	{
		const FADCombatAudioEvent& Event = Profile->Events[EventIndex];
		const FText IndexText = FText::AsNumber(EventIndex);
		const FText EventNameText = FText::FromName(Event.EventId);

		if (Event.EventId == NAME_None)
		{
			AddError(FText::Format(LOCTEXT("AudioEventIdNone", "Events #{0} 的 EventId 不能为 None。"), IndexText));
			continue;
		}

		bool bDuplicate = false;
		SeenEventIds.Add(Event.EventId, &bDuplicate);
		if (bDuplicate)
		{
			AddError(FText::Format(
				LOCTEXT("AudioEventIdDuplicate", "Events #{0} 的 EventId '{1}' 重复；同一 Profile 内必须唯一。"),
				IndexText, EventNameText));
		}

		if (Event.Variants.IsEmpty())
		{
			AddError(FText::Format(
				LOCTEXT("AudioEventVariantsEmpty", "Events #{0} '{1}' 没有配置任何音频变体。"),
				IndexText, EventNameText));
		}
		for (int32 VariantIndex = 0; VariantIndex < Event.Variants.Num(); ++VariantIndex)
		{
			if (Event.Variants[VariantIndex] == nullptr)
			{
				AddError(FText::Format(
					LOCTEXT("AudioEventVariantNull", "Events #{0} '{1}' 的变体 #{2} 为空引用。"),
					IndexText, EventNameText, FText::AsNumber(VariantIndex)));
			}
		}

		if (Event.VolumeScale < 0.0f || Event.VolumeRandomDeviation < 0.0f || Event.VolumeRandomDeviation > 1.0f)
		{
			AddError(FText::Format(
				LOCTEXT("AudioEventVolumeInvalid", "Events #{0} '{1}' 的音量数值超出合法范围。"),
				IndexText, EventNameText));
		}
		if (Event.PitchScale <= 0.0f || Event.PitchRandomDeviation < 0.0f || Event.PitchRandomDeviation > 1.0f)
		{
			AddError(FText::Format(
				LOCTEXT("AudioEventPitchInvalid", "Events #{0} '{1}' 的音调数值超出合法范围。"),
				IndexText, EventNameText));
		}

		if (Event.PlayMode == EADCombatAudioPlayMode::Sound2D && Event.Attenuation != nullptr)
		{
			AssetWarning(InAsset, FText::Format(
				LOCTEXT("AudioEvent2DAttenuationIgnored", "Events #{0} '{1}' 是 2D 播放却配置了衰减设置；该衰减不会生效。"),
				IndexText, EventNameText));
		}
	}

	if (!bAnyError)
	{
		AssetPasses(InAsset);
	}
	return bAnyError ? EDataValidationResult::Invalid : EDataValidationResult::Valid;
}

#undef LOCTEXT_NAMESPACE
