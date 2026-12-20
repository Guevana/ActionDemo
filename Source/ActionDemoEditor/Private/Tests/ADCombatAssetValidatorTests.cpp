#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/Abilities/ADGameplayAbility.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_AerialAttackBase.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_Dodge.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_Jump.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_LandingAttack.h"
#include "AbilitySystem/Attributes/ADBaseAttributeSet.h"
#include "AbilitySystem/Data/ADAbilitySet.h"
#include "AbilitySystem/Data/ADCombatActionData.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/Notifies/ADAnimNotify_AerialDescent.h"
#include "Animation/Notifies/ADAnimNotify_AttackFinished.h"
#include "Animation/Notifies/ADAnimNotify_DodgeFinished.h"
#include "Animation/Notifies/ADAnimNotifyState_HitDetection.h"
#include "Animation/Notifies/ADAnimNotifyState_CameraFrame.h"
#include "Animation/Notifies/ADAnimNotifyState_CombatSequence.h"
#include "Character/Data/ADCharacterDefinition.h"
#include "Character/Player/ADPlayerCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Blueprint.h"
#include "Character/Enemy/ADEnemyHitReactionConfigData.h"
#include "Components/Combat/ADHitDetectionProfile.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Input/Data/ADInputConfigData.h"
#include "InputAction.h"
#include "InputTriggers.h"
#include "LevelSequence.h"
#include "Misc/DataValidation.h"
#include "Misc/ScopeExit.h"
#include "UObject/Package.h"
#include "UObject/UnrealType.h"
#include "Validation/ADCombatAssetValidators.h"
#include "AnimNotifyState_MotionWarping.h"
#include "MovieScene.h"
#include "Sections/MovieSceneSlomoSection.h"
#include "Tracks/MovieSceneCameraCutTrack.h"
#include "Tracks/MovieSceneSlomoTrack.h"
#include "StateTree.h"
#include "StateTreeEditorData.h"
#include "StateTreeState.h"
#include "Tree/StateTree/Tasks/ADStateTreeTask_PlayCombatAbility.h"

namespace
{
struct FADValidationResult
{
	EDataValidationResult Result = EDataValidationResult::NotValidated;
	uint32 Errors = 0;
	uint32 Warnings = 0;
};

FADValidationResult RunValidator(UEditorValidatorBase* Validator, UObject* Asset)
{
	FDataValidationContext Context;
	const FAssetData AssetData(Asset);
	FADValidationResult Result;
	Result.Result = Validator->ValidateLoadedAsset(AssetData, Asset, Context);
	Result.Errors = Context.GetNumErrors();
	Result.Warnings = Context.GetNumWarnings();
	return Result;
}

void AddMontageSection(UAnimMontage* Montage, FName SectionName, float StartTime, FName NextSectionName)
{
	FCompositeSection Section;
	Section.SectionName = SectionName;
	Section.NextSectionName = NextSectionName;
	Section.SetTime(StartTime);
	Montage->CompositeSections.Add(Section);
}

void AddAttackFinishedNotify(UAnimMontage* Montage, float TriggerTime)
{
	FAnimNotifyEvent& NotifyEvent = Montage->Notifies.AddDefaulted_GetRef();
	NotifyEvent.Notify = NewObject<UADAnimNotify_AttackFinished>(Montage);
	NotifyEvent.SetTime(TriggerTime);
}

void AddDodgeFinishedNotify(UAnimMontage* Montage, float TriggerTime)
{
	FAnimNotifyEvent& NotifyEvent = Montage->Notifies.AddDefaulted_GetRef();
	NotifyEvent.Notify = NewObject<UADAnimNotify_DodgeFinished>(Montage);
	NotifyEvent.SetTime(TriggerTime);
}

FAnimNotifyEvent& AddCombatSequenceNotify(UAnimMontage* Montage, ULevelSequence* Sequence, float StartTime, float Duration)
{
	FAnimNotifyEvent& NotifyEvent = Montage->Notifies.AddDefaulted_GetRef();
	UADAnimNotifyState_CombatSequence* Notify = NewObject<UADAnimNotifyState_CombatSequence>(Montage);
	Notify->Sequence = Sequence;
	NotifyEvent.NotifyStateClass = Notify;
	NotifyEvent.SetTime(StartTime);
	NotifyEvent.SetDuration(Duration);
	return NotifyEvent;
}

ULevelSequence* CreateCombatSequence(const bool bAddCameraCut = true)
{
	ULevelSequence* Sequence = NewObject<ULevelSequence>();
	Sequence->Initialize();
	UMovieScene* MovieScene = Sequence->GetMovieScene();
	MovieScene->SetTickResolutionDirectly(FFrameRate(30, 1));
	MovieScene->SetDisplayRate(FFrameRate(30, 1));
	MovieScene->SetPlaybackRange(0, 151);
	if (bAddCameraCut)
	{
		UMovieSceneCameraCutTrack* Track = MovieScene->AddTrack<UMovieSceneCameraCutTrack>();
		UMovieSceneSection* Section = Track->CreateNewSection();
		Section->SetRange(TRange<FFrameNumber>(0, 151));
		Track->AddSection(*Section);
	}
	return Sequence;
}

UAnimMontage* CreateValidatorTestMontage(const TCHAR* AssetName)
{
	UPackage* Package = CreatePackage(*FString::Printf(TEXT("/Game/ActionDemo/Tests/%s"), AssetName));
	return NewObject<UAnimMontage>(Package, AssetName);
}

UAnimMontage* CreateTestDodgeMontage(UAnimSequence* Sequence, const bool bAddDodgeFinished)
{
	UAnimMontage* Montage = NewObject<UAnimMontage>();
	FSlotAnimationTrack& SlotTrack = Montage->SlotAnimTracks.AddDefaulted_GetRef();
	SlotTrack.SlotName = TEXT("FullBodySlot");
	FAnimSegment& Segment = SlotTrack.AnimTrack.AnimSegments.AddDefaulted_GetRef();
	Segment.SetAnimReference(Sequence);
	if (bAddDodgeFinished)
	{
		AddDodgeFinishedNotify(Montage, 0.5f);
	}
	return Montage;
}

UADCombatActionData* CreateLandingAttackActionData()
{
	UADCombatActionData* ActionData = NewObject<UADCombatActionData>();
	ActionData->bAutoPlayMontage = true;
	ActionData->bUpdateLockOnWarpTargetOnCommit = false;
	ActionData->AttackMontage = NewObject<UAnimMontage>(ActionData);
	FAnimNotifyEvent& DescentNotifyEvent = ActionData->AttackMontage->Notifies.AddDefaulted_GetRef();
	DescentNotifyEvent.Notify = NewObject<UADAnimNotify_AerialDescent>(ActionData->AttackMontage);
	DescentNotifyEvent.SetTime(0.5f);
	return ActionData;
}

FADValidationResult ValidateAbilityClass(TSubclassOf<UADGameplayAbility> AbilityClass)
{
	UADCharacterDefinition* Definition = NewObject<UADCharacterDefinition>();
	Definition->AttributeSetClass = UADBaseAttributeSet::StaticClass();
	UADAbilitySet* AbilitySet = NewObject<UADAbilitySet>(Definition);
	FADAbilitySetAbility AbilityEntry;
	AbilityEntry.AbilityClass = AbilityClass;
	AbilitySet->Abilities.Add(AbilityEntry);
	Definition->AbilitySets.Add(AbilitySet);
	return RunValidator(NewObject<UADAssetValidator_CharacterDefinition>(), Definition);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FADCombatAssetValidatorInjectionTest,
	"ActionDemo.Validation.DeliberateMisconfiguration",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FADCombatAssetValidatorInjectionTest::RunTest(const FString& Parameters)
{
	{
		auto* Blueprint = LoadObject<UBlueprint>(nullptr, TEXT("/Game/ActionDemo/Characters/BaseMan/Blueprints/BP_BaseMan.BP_BaseMan"));
		if (!TestTrue(TEXT("BaseMan 已编译"), Blueprint && Blueprint->GeneratedClass)) return false;
		auto* Mesh = Blueprint->GeneratedClass->GetDefaultObject<AADPlayerCharacter>()->GetMesh();
		auto* AnimClass = FindFProperty<FClassProperty>(USkeletalMeshComponent::StaticClass(), TEXT("AnimClass"));
		if (!TestNotNull(TEXT("主网格 AnimClass 属性"), AnimClass)) return false;
		UObject* Original = AnimClass->GetObjectPropertyValue_InContainer(Mesh);
		ON_SCOPE_EXIT { AnimClass->SetObjectPropertyValue_InContainer(Mesh, Original); };
		TestEqual(TEXT("可播放的 BaseMan 配置"), RunValidator(NewObject<UADAssetValidator_PlayerCharacterBlueprint>(), Blueprint).Result,
			EDataValidationResult::Valid);
		AnimClass->SetObjectPropertyValue_InContainer(Mesh, nullptr);
		TestEqual(TEXT("主网格缺动画蓝图应拒绝"), RunValidator(NewObject<UADAssetValidator_PlayerCharacterBlueprint>(), Blueprint).Result,
			EDataValidationResult::Invalid);
	}
	{
		auto* Dodge = LoadClass<UADGameplayAbility_Dodge>(nullptr, TEXT("/Game/ActionDemo/Characters/Shared/GAS/GA_Dodge.GA_Dodge_C"));
		if (!TestNotNull(TEXT("共享闪避"), Dodge)) return false;
		TMap<FObjectProperty*, UObject*> SavedMontages;
		auto* CDO = Dodge->GetDefaultObject();
		ON_SCOPE_EXIT
		{
			for (const auto& Pair : SavedMontages) Pair.Key->SetObjectPropertyValue_InContainer(CDO, Pair.Value);
		};
		for (const FName Name : {FName("NormalForwardDodgeMontage"), FName("NormalBackwardDodgeMontage"),
			FName("PerfectForwardDodgeMontage"), FName("PerfectBackwardDodgeMontage")})
		{
			auto* Property = FindFProperty<FObjectProperty>(Dodge, Name);
			if (!TestNotNull(TEXT("闪避动画字段"), Property)) return false;
			SavedMontages.Add(Property, Property->GetObjectPropertyValue_InContainer(CDO));
			Property->SetObjectPropertyValue_InContainer(CDO, nullptr);
		}
		TestTrue(TEXT("全部留空也必须报四项错误"), ValidateAbilityClass(Dodge).Errors >= 4);
	}
	{
		UADCombatActionData* ActionData = NewObject<UADCombatActionData>();
		ActionData->AttackMontage = NewObject<UAnimMontage>(ActionData);
		ActionData->bAutoPlayMontage = true;

		const FADValidationResult Result = RunValidator(NewObject<UADAssetValidator_CombatAction>(), ActionData);
		TestEqual(TEXT("ActionData 注错应判定 Invalid"), Result.Result, EDataValidationResult::Invalid);
		TestTrue(TEXT("缺完成通知应产生 Error"), Result.Errors >= 1);
	}

	{
		UPackage* Package = CreatePackage(TEXT("/Game/ActionDemo/Tests/AM_NativeMotionWarpingValidator"));
		UAnimMontage* Montage = NewObject<UAnimMontage>(Package, TEXT("AM_NativeMotionWarpingValidator"));
		FAnimNotifyEvent& NotifyEvent = Montage->Notifies.AddDefaulted_GetRef();
		NotifyEvent.NotifyStateClass = NewObject<UAnimNotifyState_MotionWarping>(Montage);
		const FADValidationResult Result = RunValidator(NewObject<UADAssetValidator_MotionWarpingAnimation>(), Montage);
		TestEqual(TEXT("原生 MotionWarping 通知应判定 Invalid"), Result.Result, EDataValidationResult::Invalid);
		TestTrue(TEXT("原生 MotionWarping 通知应产生 Error"), Result.Errors >= 1);
	}

	{
		auto* Action = NewObject<UADCombatActionData>();
		auto* Montage = NewObject<UAnimMontage>(Action);
		Action->AttackMontage = Montage;
		Action->bAutoPlayMontage = true;
		AddCombatSequenceNotify(Montage, CreateCombatSequence(), 0.0f, 151.0f / 30.0f);
		AddAttackFinishedNotify(Montage, 4.38f);
		const auto Early = RunValidator(NewObject<UADAssetValidator_CombatAction>(), Action);
		TestTrue(TEXT("不能在特写结束前完成动作"), Early.Errors > 0);
		Montage->Notifies.Last().SetTime(5.1f);
		const auto Valid = RunValidator(NewObject<UADAssetValidator_CombatAction>(), Action);
		TestEqual(TEXT("特写结束后单个完成通知可用"), Valid.Errors, 0);
		AddAttackFinishedNotify(Montage, 6.0f);
		const auto Duplicate = RunValidator(NewObject<UADAssetValidator_CombatAction>(), Action);
		TestTrue(TEXT("特写动作拒绝重复完成通知"), Duplicate.Errors > 0);
	}

	{
		UAnimMontage* Montage = CreateValidatorTestMontage(TEXT("AM_CombatSequenceMissing"));
		AddCombatSequenceNotify(Montage, nullptr, 0.0f, 151.0f / 30.0f);
		const FADValidationResult Result = RunValidator(NewObject<UADAssetValidator_MotionWarpingAnimation>(), Montage);
		TestEqual(TEXT("空 Combat Sequence 应判定 Invalid"), Result.Result, EDataValidationResult::Invalid);
	}

	{
		UAnimMontage* Montage = CreateValidatorTestMontage(TEXT("AM_CombatSequenceNoCut"));
		AddCombatSequenceNotify(Montage, CreateCombatSequence(false), 0.0f, 151.0f / 30.0f);
		const FADValidationResult Result = RunValidator(NewObject<UADAssetValidator_MotionWarpingAnimation>(), Montage);
		TestEqual(TEXT("缺 Camera Cut 应判定 Invalid"), Result.Result, EDataValidationResult::Invalid);
	}

	{
		UAnimMontage* Montage = CreateValidatorTestMontage(TEXT("AM_CombatSequenceDuration"));
		AddCombatSequenceNotify(Montage, CreateCombatSequence(), 0.0f, 1.0f);
		const FADValidationResult Result = RunValidator(NewObject<UADAssetValidator_MotionWarpingAnimation>(), Montage);
		TestEqual(TEXT("Sequence 时长不匹配应判定 Invalid"), Result.Result, EDataValidationResult::Invalid);
	}

	{
		UAnimMontage* Montage = CreateValidatorTestMontage(TEXT("AM_CombatSequenceSlomo"));
		ULevelSequence* Sequence = CreateCombatSequence();
		UMovieSceneSlomoTrack* Track = Sequence->GetMovieScene()->AddTrack<UMovieSceneSlomoTrack>();
		UMovieSceneSlomoSection* Section = CastChecked<UMovieSceneSlomoSection>(Track->CreateNewSection());
		Section->SetRange(TRange<FFrameNumber>(0, 151));
		Section->FloatCurve.SetDefault(0.0f);
		Track->AddSection(*Section);
		AddCombatSequenceNotify(Montage, Sequence, 0.0f, 151.0f / 30.0f);
		const FADValidationResult Result = RunValidator(NewObject<UADAssetValidator_MotionWarpingAnimation>(), Montage);
		TestEqual(TEXT("非正慢动作值应判定 Invalid"), Result.Result, EDataValidationResult::Invalid);
	}

	{
		UAnimMontage* Montage = CreateValidatorTestMontage(TEXT("AM_CombatSequenceOverlap"));
		AddCombatSequenceNotify(Montage, CreateCombatSequence(), 0.0f, 151.0f / 30.0f);
		FAnimNotifyEvent& CameraEvent = Montage->Notifies.AddDefaulted_GetRef();
		CameraEvent.NotifyStateClass = NewObject<UADAnimNotifyState_CameraFrame>(Montage);
		CameraEvent.SetTime(1.0f);
		CameraEvent.SetDuration(1.0f);
		const FADValidationResult Result = RunValidator(NewObject<UADAssetValidator_MotionWarpingAnimation>(), Montage);
		TestEqual(TEXT("Combat Sequence 与 Camera Frame 重叠应判定 Invalid"), Result.Result, EDataValidationResult::Invalid);
	}

	{
		UADHitDetectionProfile* Profile = NewObject<UADHitDetectionProfile>();
		Profile->Volumes.Reset();
		const FADValidationResult Result = RunValidator(NewObject<UADAssetValidator_HitDetectionProfile>(), Profile);
		TestEqual(TEXT("空体积 Hit Profile 应判定 Invalid"), Result.Result, EDataValidationResult::Invalid);
		TestTrue(TEXT("空体积 Hit Profile 应产生 Error"), Result.Errors >= 1);
	}

	{
		UADHitDetectionProfile* Profile = NewObject<UADHitDetectionProfile>();
		FADHitVolumeDefinition InvalidSegment;
		InvalidSegment.AnchorMode = EADHitAnchorMode::MeshSegmentFollow;
		InvalidSegment.Shape = EADHitVolumeShape::Sphere;
		Profile->Volumes.Add(InvalidSegment);
		const FADValidationResult Result = RunValidator(NewObject<UADAssetValidator_HitDetectionProfile>(), Profile);
		TestEqual(TEXT("错误双锚点体积应判定 Invalid"), Result.Result, EDataValidationResult::Invalid);
		TestTrue(TEXT("错误双锚点体积应产生 Error"), Result.Errors >= 1);
	}

	{
		UADHitDetectionProfile* Profile = NewObject<UADHitDetectionProfile>();
		Profile->TargetReaction.bLaunchTarget = true;
		Profile->TargetReaction.LaunchVelocity.Z = 0.0f;
		const FADValidationResult Result = RunValidator(NewObject<UADAssetValidator_HitDetectionProfile>(), Profile);
		TestEqual(TEXT("挑飞速度 Z 非正应判定 Invalid"), Result.Result, EDataValidationResult::Invalid);
		TestTrue(TEXT("错误挑飞速度应产生 Error"), Result.Errors >= 1);
	}

	{
		UADEnemyHitReactionConfigData* Config = NewObject<UADEnemyHitReactionConfigData>();
		const FADValidationResult Result = RunValidator(NewObject<UADAssetValidator_EnemyHitReactionConfig>(), Config);
		TestEqual(TEXT("缺双受击 Montage 应判定 Invalid"), Result.Result, EDataValidationResult::Invalid);
		TestTrue(TEXT("缺双受击 Montage 应产生 Error"), Result.Errors >= 1);
	}

	{
		UADEnemyHitReactionConfigData* Config = NewObject<UADEnemyHitReactionConfigData>();
		Config->AirReactionMontage = NewObject<UAnimMontage>(Config);
		Config->GroundReactionMontage = NewObject<UAnimMontage>(Config);
		const FADValidationResult Result = RunValidator(NewObject<UADAssetValidator_EnemyHitReactionConfig>(), Config);
		TestEqual(TEXT("双受击 Montage 未绑定 Skeleton 应判定 Invalid"), Result.Result, EDataValidationResult::Invalid);
		TestTrue(TEXT("双受击 Montage 未绑定 Skeleton 应产生 Error"), Result.Errors >= 1);
	}

	{
		UADCombatActionData* ActionData = NewObject<UADCombatActionData>();
		ActionData->AttackMontage = NewObject<UAnimMontage>(ActionData);
		ActionData->bAutoPlayMontage = true;
		AddAttackFinishedNotify(ActionData->AttackMontage, 1.0f);
		FAnimNotifyEvent& HitNotifyEvent = ActionData->AttackMontage->Notifies.AddDefaulted_GetRef();
		HitNotifyEvent.NotifyStateClass = NewObject<UADAnimNotifyState_HitDetection>(ActionData->AttackMontage);
		HitNotifyEvent.SetTime(0.2f);

		const FADValidationResult Result = RunValidator(NewObject<UADAssetValidator_CombatAction>(), ActionData);
		TestEqual(TEXT("命中通知缺 Profile 应判定 Invalid"), Result.Result, EDataValidationResult::Invalid);
		TestTrue(TEXT("命中通知缺 Profile 应产生 Error"), Result.Errors >= 1);
	}

	{
		UADCombatActionData* ActionData = NewObject<UADCombatActionData>();
		const FADValidationResult Result = RunValidator(NewObject<UADAssetValidator_CombatAction>(), ActionData);
		TestEqual(TEXT("只有 Warning 的 ActionData 仍应判定 Valid"), Result.Result, EDataValidationResult::Valid);
		TestTrue(TEXT("空取消规则列表应产生 Warning"), Result.Warnings >= 1);
		ActionData->NoCancelReason = TEXT("   ");
		TestTrue(TEXT("空白不能代替设计说明"),
			RunValidator(NewObject<UADAssetValidator_CombatAction>(), ActionData).Warnings >= 1);
		ActionData->NoCancelReason = TEXT("独立收招，只允许硬中断");
		const auto Explained = RunValidator(NewObject<UADAssetValidator_CombatAction>(), ActionData);
		TestEqual(TEXT("显式不允许普通取消无警告"), Explained.Warnings, 0u);
		ActionData->CancelRules.AddDefaulted_GetRef().InputTag = FGameplayTag::RequestGameplayTag(TEXT("Input.Dodge"));
		TestEqual(TEXT("取消规则与不允许普通取消冲突"),
			RunValidator(NewObject<UADAssetValidator_CombatAction>(), ActionData).Result, EDataValidationResult::Invalid);
	}

	{
		UADCombatActionData* ActionData = NewObject<UADCombatActionData>();
		FADCombatCancelRule& Rule = ActionData->CancelRules.AddDefaulted_GetRef();
		Rule.InputTag = FGameplayTag::RequestGameplayTag(TEXT("Input.Dodge"));
		Rule.RequiredWindowTag = FGameplayTag::RequestGameplayTag(TEXT("Input.Jump"));
		Rule.MinActionElapsedTime = 2.0f;
		Rule.MaxActionElapsedTime = 1.0f;
		Rule.OwnerConditions.AttributeConditions.AddDefaulted();
		const FADValidationResult Result = RunValidator(NewObject<UADAssetValidator_CombatAction>(), ActionData);
		TestEqual(TEXT("错误窗口、时间和 OwnerConditions 应判定 Invalid"), Result.Result, EDataValidationResult::Invalid);
		TestTrue(TEXT("三类取消规则错误应分别报告"), Result.Errors >= 3);
	}

	{
		UADGameplayAbility_AerialAttackBase* AerialCDO = GetMutableDefault<UADGameplayAbility_AerialAttackBase>();
		UADCombatActionData* SavedActionData = AerialCDO->ActionData;
		FGameplayTag& MutableFamily = const_cast<FGameplayTag&>(AerialCDO->GetComboFamilyTag());
		const FGameplayTag SavedFamily = MutableFamily;
		ON_SCOPE_EXIT
		{
			AerialCDO->ActionData = SavedActionData;
			MutableFamily = SavedFamily;
		};

		MutableFamily = FGameplayTag::RequestGameplayTag(TEXT("Ability.CommonAttack.1"));
		AerialCDO->ActionData = NewObject<UADCombatActionData>();
		AerialCDO->ActionData->AttackMontage = NewObject<UAnimMontage>(AerialCDO->ActionData);
		AerialCDO->ActionData->bAutoPlayMontage = true;
		const FADValidationResult Result = ValidateAbilityClass(UADGameplayAbility_AerialAttackBase::StaticClass());
		TestEqual(TEXT("普通空攻缺下降通知应判定 Invalid"), Result.Result, EDataValidationResult::Invalid);
		TestTrue(TEXT("普通空攻缺下降通知应产生 Error"), Result.Errors >= 1);
	}

	UADGameplayAbility_LandingAttack* LandingCDO = GetMutableDefault<UADGameplayAbility_LandingAttack>();
	UADCombatActionData* SavedLandingActionData = LandingCDO->ActionData;
	FGameplayTag& MutableLandingFamily = const_cast<FGameplayTag&>(LandingCDO->GetComboFamilyTag());
	const FGameplayTag SavedLandingFamily = MutableLandingFamily;
	FName& MutableStartSectionName = const_cast<FName&>(LandingCDO->GetStartSectionName());
	FName& MutableLoopSectionName = const_cast<FName&>(LandingCDO->GetLoopSectionName());
	FName& MutableEndSectionName = const_cast<FName&>(LandingCDO->GetEndSectionName());
	const FName SavedStartSectionName = MutableStartSectionName;
	const FName SavedLoopSectionName = MutableLoopSectionName;
	const FName SavedEndSectionName = MutableEndSectionName;
	ON_SCOPE_EXIT
	{
		LandingCDO->ActionData = SavedLandingActionData;
		MutableLandingFamily = SavedLandingFamily;
		MutableStartSectionName = SavedStartSectionName;
		MutableLoopSectionName = SavedLoopSectionName;
		MutableEndSectionName = SavedEndSectionName;
	};
	MutableLandingFamily = FGameplayTag::RequestGameplayTag(TEXT("Ability.CommonAttack.1"));
	MutableStartSectionName = TEXT("Start");
	MutableLoopSectionName = TEXT("Loop");
	MutableEndSectionName = TEXT("End");

	{
		LandingCDO->ActionData = CreateLandingAttackActionData();
		MutableLoopSectionName = MutableStartSectionName;
		const FADValidationResult Result = ValidateAbilityClass(UADGameplayAbility_LandingAttack::StaticClass());
		TestEqual(TEXT("下落攻击 Section 名重名应判定 Invalid"), Result.Result, EDataValidationResult::Invalid);
		TestTrue(TEXT("Section 名重名应在其他 Montage 注错之外额外产生 Error"), Result.Errors >= 2);
		MutableLoopSectionName = TEXT("Loop");
	}

	{
		LandingCDO->ActionData = CreateLandingAttackActionData();
		AddMontageSection(LandingCDO->ActionData->AttackMontage, TEXT("Start"), 0.0f, TEXT("Loop"));
		AddMontageSection(LandingCDO->ActionData->AttackMontage, TEXT("Loop"), 1.0f, TEXT("Loop"));
		AddAttackFinishedNotify(LandingCDO->ActionData->AttackMontage, 1.5f);
		const FADValidationResult Result = ValidateAbilityClass(UADGameplayAbility_LandingAttack::StaticClass());
		TestEqual(TEXT("下落攻击缺 End Section 应判定 Invalid"), Result.Result, EDataValidationResult::Invalid);
		TestTrue(TEXT("缺 End Section 应产生 Error"), Result.Errors >= 1);
	}

	{
		LandingCDO->ActionData = CreateLandingAttackActionData();
		AddMontageSection(LandingCDO->ActionData->AttackMontage, TEXT("Start"), 0.0f, TEXT("End"));
		AddMontageSection(LandingCDO->ActionData->AttackMontage, TEXT("Loop"), 1.0f, NAME_None);
		AddMontageSection(LandingCDO->ActionData->AttackMontage, TEXT("End"), 2.0f, NAME_None);
		AddAttackFinishedNotify(LandingCDO->ActionData->AttackMontage, 2.1f);
		const FADValidationResult Result = ValidateAbilityClass(UADGameplayAbility_LandingAttack::StaticClass());
		TestEqual(TEXT("下落攻击错误 Section 拓扑应判定 Invalid"), Result.Result, EDataValidationResult::Invalid);
		TestTrue(TEXT("错误 Section 拓扑应产生 Error"), Result.Errors >= 1);
	}

	{
		LandingCDO->ActionData = CreateLandingAttackActionData();
		AddMontageSection(LandingCDO->ActionData->AttackMontage, TEXT("Start"), 0.0f, TEXT("Loop"));
		AddMontageSection(LandingCDO->ActionData->AttackMontage, TEXT("Loop"), 1.0f, TEXT("Loop"));
		AddMontageSection(LandingCDO->ActionData->AttackMontage, TEXT("End"), 2.0f, NAME_None);
		AddAttackFinishedNotify(LandingCDO->ActionData->AttackMontage, 1.5f);
		const FADValidationResult Result = ValidateAbilityClass(UADGameplayAbility_LandingAttack::StaticClass());
		TestEqual(TEXT("完成通知不在 End Section 应判定 Invalid"), Result.Result, EDataValidationResult::Invalid);
		TestTrue(TEXT("完成通知位置错误应产生 Error"), Result.Errors >= 1);
	}

	{
		UADInputConfigData* InputConfig = NewObject<UADInputConfigData>();
		InputConfig->MappingContexts.AddDefaulted();
		const FADValidationResult Result = RunValidator(NewObject<UADAssetValidator_InputConfig>(), InputConfig);
		TestEqual(TEXT("空 MappingContext 应判定 Invalid"), Result.Result, EDataValidationResult::Invalid);
		TestTrue(TEXT("空 MappingContext 应产生 Error"), Result.Errors >= 1);
	}

	{
		UADInputConfigData* InputConfig = NewObject<UADInputConfigData>();
		FADAbilityInputBinding Binding;
		Binding.InputAction = NewObject<UInputAction>(InputConfig);
		Binding.InputTag = FGameplayTag::RequestGameplayTag(TEXT("Input.Dodge"));
		InputConfig->AbilityInputBindings.Add(Binding);
		Binding.InputAction = NewObject<UInputAction>(InputConfig);
		InputConfig->AbilityInputBindings.Add(Binding);
		const FADValidationResult Result = RunValidator(NewObject<UADAssetValidator_InputConfig>(), InputConfig);
		TestEqual(TEXT("重复 InputTag 只产生 Warning"), Result.Result, EDataValidationResult::Valid);
		TestTrue(TEXT("重复 InputTag 应产生 Warning"), Result.Warnings >= 1);
	}

	{
		UADInputConfigData* InputConfig = NewObject<UADInputConfigData>();
		FADAbilityInputBinding Binding;
		Binding.InputAction = NewObject<UInputAction>(InputConfig);
		Binding.InputTag = FGameplayTag::RequestGameplayTag(TEXT("Input.Dodge"));
		InputConfig->AbilityInputBindings.Add(Binding);
		Binding.InputTag = FGameplayTag::RequestGameplayTag(TEXT("Input.Jump"));
		InputConfig->AbilityInputBindings.Add(Binding);
		const FADValidationResult Result = RunValidator(NewObject<UADAssetValidator_InputConfig>(), InputConfig);
		TestEqual(TEXT("重复 InputAction 应判定 Invalid"), Result.Result, EDataValidationResult::Invalid);
		TestTrue(TEXT("重复 InputAction 应产生 Error"), Result.Errors >= 1);
	}

	{
		UADInputConfigData* InputConfig = NewObject<UADInputConfigData>();
		FADAbilityInputBinding Binding;
		Binding.InputAction = NewObject<UInputAction>(InputConfig);
		Binding.InputTag = FGameplayTag::RequestGameplayTag(TEXT("Input.Attack.Trigger"));
		Binding.DispatchMode = EADInputDispatchMode::BufferedStateTree;
		Binding.TriggerEvent = ETriggerEvent::Triggered;
		InputConfig->AbilityInputBindings.Add(Binding);
		const FADValidationResult Result = RunValidator(NewObject<UADAssetValidator_InputConfig>(), InputConfig);
		TestEqual(TEXT("持续 Triggered 缓冲输入应判定 Invalid"), Result.Result, EDataValidationResult::Invalid);
	}

	{
		UADInputConfigData* InputConfig = NewObject<UADInputConfigData>();
		FADAbilityInputBinding Binding;
		Binding.InputAction = NewObject<UInputAction>(InputConfig);
		UInputTriggerHold* Hold = NewObject<UInputTriggerHold>(Binding.InputAction);
		Hold->bIsOneShot = true;
		Binding.InputAction->Triggers.Add(Hold);
		Binding.InputTag = FGameplayTag::RequestGameplayTag(TEXT("Input.Attack.Trigger"));
		Binding.DispatchMode = EADInputDispatchMode::BufferedStateTree;
		Binding.TriggerEvent = ETriggerEvent::Triggered;
		InputConfig->AbilityInputBindings.Add(Binding);
		const FADValidationResult Result = RunValidator(NewObject<UADAssetValidator_InputConfig>(), InputConfig);
		TestEqual(TEXT("OneShot Hold 缓冲输入应通过"), Result.Result, EDataValidationResult::Valid);
	}

	{
		UPackage* Package = CreatePackage(TEXT("/Game/ActionDemo/Characters/BaseMan/Tests/ST_MissingAction"));
		UStateTree* StateTree = NewObject<UStateTree>(Package, TEXT("ST_MissingAction"));
		NewObject<UADStateTreeTask_PlayCombatAbility>(StateTree);
		const FADValidationResult Result = RunValidator(NewObject<UADAssetValidator_PlayerCombatStateTree>(), StateTree);
		TestEqual(TEXT("BaseMan 玩家任务空 ActionTag 应判定 Invalid"), Result.Result, EDataValidationResult::Invalid);
	}
	{
		UPackage* Package = CreatePackage(TEXT("/Game/ActionDemo/Characters/Feixue/Tests/ST_MissingConsumedInput"));
		UStateTree* StateTree = NewObject<UStateTree>(Package, TEXT("ST_MissingConsumedInput"));
		UADStateTreeTask_PlayCombatAbility* Task = NewObject<UADStateTreeTask_PlayCombatAbility>(StateTree);
		FStructProperty* ActionTagProperty = FindFProperty<FStructProperty>(
			UADStateTreeTask_PlayCombatAbility::StaticClass(), TEXT("ActionTag"));
		if (TestNotNull(TEXT("应能反射 StateTree Task ActionTag"), ActionTagProperty))
		{
			*ActionTagProperty->ContainerPtrToValuePtr<FGameplayTag>(Task) =
				FGameplayTag::RequestGameplayTag(TEXT("Ability.CommonAttack.1"));
		}
		const FADValidationResult Result = RunValidator(NewObject<UADAssetValidator_PlayerCombatStateTree>(), StateTree);
		TestEqual(TEXT("玩家任务缺 ConsumedInputTag 应判定 Invalid"), Result.Result, EDataValidationResult::Invalid);
	}

	{
		UPackage* Package = CreatePackage(TEXT("/Game/ActionDemo/Characters/Feixue/Tests/ST_MismatchedConsumedInput"));
		UStateTree* StateTree = NewObject<UStateTree>(Package, TEXT("ST_MismatchedConsumedInput"));
		UStateTreeEditorData* EditorData = NewObject<UStateTreeEditorData>(StateTree);
		StateTree->EditorData = EditorData;
		UStateTreeState* State = NewObject<UStateTreeState>(EditorData);
		EditorData->SubTrees.Add(State);
		State->bHasRequiredEventToEnter = true;
		State->RequiredEventToEnter.Tag = FGameplayTag::RequestGameplayTag(TEXT("Input.Attack.Light"));

		UADStateTreeTask_PlayCombatAbility* Task = NewObject<UADStateTreeTask_PlayCombatAbility>(StateTree);
		FStructProperty* ActionTagProperty = FindFProperty<FStructProperty>(
			UADStateTreeTask_PlayCombatAbility::StaticClass(), TEXT("ActionTag"));
		FStructProperty* ConsumedInputTagProperty = FindFProperty<FStructProperty>(
			UADStateTreeTask_PlayCombatAbility::StaticClass(), TEXT("ConsumedInputTag"));
		if (TestNotNull(TEXT("应能反射 ActionTag"), ActionTagProperty)
			&& TestNotNull(TEXT("应能反射 ConsumedInputTag"), ConsumedInputTagProperty))
		{
			*ActionTagProperty->ContainerPtrToValuePtr<FGameplayTag>(Task) =
				FGameplayTag::RequestGameplayTag(TEXT("Ability.CommonAttack.1"));
			*ConsumedInputTagProperty->ContainerPtrToValuePtr<FGameplayTag>(Task) =
				FGameplayTag::RequestGameplayTag(TEXT("Input.Dodge"));
		}
		FStateTreeEditorNode& TaskNode = State->Tasks.AddDefaulted_GetRef();
		TaskNode.InstanceObject = Task;
		const FADValidationResult MismatchResult = RunValidator(NewObject<UADAssetValidator_PlayerCombatStateTree>(), StateTree);
		TestEqual(TEXT("ConsumedInputTag 与事件不匹配应判定 Invalid"), MismatchResult.Result, EDataValidationResult::Invalid);

		*ConsumedInputTagProperty->ContainerPtrToValuePtr<FGameplayTag>(Task) = State->RequiredEventToEnter.Tag;
		const FADValidationResult MatchResult = RunValidator(NewObject<UADAssetValidator_PlayerCombatStateTree>(), StateTree);
		TestEqual(TEXT("ConsumedInputTag 与事件匹配应通过"), MatchResult.Result, EDataValidationResult::Valid);
	}

	{
		UPackage* PlayerPackage = CreatePackage(TEXT("/Game/ActionDemo/Characters/Feixue/Tests/GA_InvalidEnemyReference"));
		UBlueprintGeneratedClass* PlayerAbilityClass = NewObject<UBlueprintGeneratedClass>(PlayerPackage, TEXT("GA_InvalidEnemyReference_C"));
		PlayerAbilityClass->SetSuperStruct(UADGameplayAbility::StaticClass());
		UPackage* EnemyPackage = CreatePackage(TEXT("/Game/ActionDemo/Enemies/Tests/DA_InvalidEnemyDefinition"));
		UADCharacterDefinition* Definition = NewObject<UADCharacterDefinition>(EnemyPackage, TEXT("DA_InvalidEnemyDefinition"));
		Definition->AttributeSetClass = UADBaseAttributeSet::StaticClass();
		UADAbilitySet* AbilitySet = NewObject<UADAbilitySet>(Definition);
		FADAbilitySetAbility AbilityEntry;
		AbilityEntry.AbilityClass = PlayerAbilityClass;
		AbilitySet->Abilities.Add(AbilityEntry);
		Definition->AbilitySets.Add(AbilitySet);

		const FADValidationResult Result = RunValidator(NewObject<UADAssetValidator_CharacterDefinition>(), Definition);
		TestEqual(TEXT("敌人 Definition 跨玩家目录引用应判定 Invalid"), Result.Result, EDataValidationResult::Invalid);
		TestTrue(TEXT("敌人 Definition 跨玩家目录引用应产生 Error"), Result.Errors >= 1);
	}

	{
		UADGameplayAbility_Dodge* DodgeCDO = GetMutableDefault<UADGameplayAbility_Dodge>();
		const FADAbilityConditionSet SavedActivationConditions = DodgeCDO->ActivationConditions;
		const TArray<FADAbilitySuccessfulEndRule> SavedSuccessfulCommitRules = DodgeCDO->SuccessfulCommitRules;
		const TArray<FADAbilitySuccessfulEndRule> SavedSuccessfulEndRules = DodgeCDO->SuccessfulEndRules;
		ON_SCOPE_EXIT
		{
			DodgeCDO->ActivationConditions = SavedActivationConditions;
			DodgeCDO->SuccessfulCommitRules = SavedSuccessfulCommitRules;
			DodgeCDO->SuccessfulEndRules = SavedSuccessfulEndRules;
		};

		DodgeCDO->ActivationConditions.AttributeConditions.AddDefaulted();
		DodgeCDO->SuccessfulCommitRules.AddDefaulted();
		DodgeCDO->SuccessfulEndRules.AddDefaulted();
		const FADValidationResult Result = ValidateAbilityClass(UADGameplayAbility_Dodge::StaticClass());
		TestEqual(TEXT("无效角色机制配置应判定 Invalid"), Result.Result, EDataValidationResult::Invalid);
		TestTrue(TEXT("空 Attribute 与两类空成功规则应分别产生 Error"), Result.Errors >= 3);
	}

	{
		UClass* FeixueDodgeClass = LoadObject<UClass>(
			nullptr,
			TEXT("/Game/ActionDemo/Characters/Feixue/GAS/GA_Feixue_Dodge.GA_Feixue_Dodge_C"));
		UADGameplayAbility_Dodge* DodgeCDO = FeixueDodgeClass != nullptr
			? Cast<UADGameplayAbility_Dodge>(FeixueDodgeClass->GetDefaultObject())
			: nullptr;
		FObjectProperty* PerfectForwardProperty = DodgeCDO != nullptr
			? FindFProperty<FObjectProperty>(FeixueDodgeClass, TEXT("PerfectForwardDodgeMontage"))
			: nullptr;
		UAnimSequence* DodgeSequence = LoadObject<UAnimSequence>(
			nullptr,
			TEXT("/Game/ActionDemo/Characters/Feixue/Animations/Sequences/Locomotion/AS_Feixue_Move_Limit_F.AS_Feixue_Move_Limit_F"));
		if (TestNotNull(TEXT("应能加载 Feixue Dodge CDO"), DodgeCDO)
			&& TestNotNull(TEXT("应能反射完美前闪 Montage 属性"), PerfectForwardProperty)
			&& TestNotNull(TEXT("应能加载完美前闪序列"), DodgeSequence))
		{
			UObject* SavedPerfectForward = PerfectForwardProperty->GetObjectPropertyValue_InContainer(DodgeCDO);
			const bool bSavedRootMotion = DodgeSequence->bEnableRootMotion;
			ON_SCOPE_EXIT
			{
				PerfectForwardProperty->SetObjectPropertyValue_InContainer(DodgeCDO, SavedPerfectForward);
				DodgeSequence->bEnableRootMotion = bSavedRootMotion;
			};

			PerfectForwardProperty->SetObjectPropertyValue_InContainer(DodgeCDO, nullptr);
			FADValidationResult Result = ValidateAbilityClass(FeixueDodgeClass);
			TestEqual(TEXT("Dodge 蓝图缺完美 Montage 应判定 Invalid"), Result.Result, EDataValidationResult::Invalid);
			TestTrue(TEXT("缺完美 Montage 应产生 Error"), Result.Errors >= 1);

			PerfectForwardProperty->SetObjectPropertyValue_InContainer(
				DodgeCDO,
				CreateTestDodgeMontage(DodgeSequence, /*bAddDodgeFinished=*/false));
			Result = ValidateAbilityClass(FeixueDodgeClass);
			TestTrue(TEXT("Dodge Montage 缺 AD Dodge Finished 应产生 Error"), Result.Errors >= 1);

			DodgeSequence->bEnableRootMotion = false;
			PerfectForwardProperty->SetObjectPropertyValue_InContainer(
				DodgeCDO,
				CreateTestDodgeMontage(DodgeSequence, /*bAddDodgeFinished=*/true));
			Result = ValidateAbilityClass(FeixueDodgeClass);
			TestTrue(TEXT("Dodge Montage 序列未启用 Root Motion 应产生 Error"), Result.Errors >= 1);
		}
	}

	{
		UADGameplayAbility_AerialAttackBase* AttackCDO = GetMutableDefault<UADGameplayAbility_AerialAttackBase>();
		const TArray<FADAbilitySuccessfulEndRule> SavedSuccessfulHitRules = AttackCDO->SuccessfulHitRules;
		ON_SCOPE_EXIT
		{
			AttackCDO->SuccessfulHitRules = SavedSuccessfulHitRules;
		};

		AttackCDO->SuccessfulHitRules.AddDefaulted();
		const FADValidationResult Result = ValidateAbilityClass(UADGameplayAbility_AerialAttackBase::StaticClass());
		TestEqual(TEXT("空命中规则应判定 Invalid"), Result.Result, EDataValidationResult::Invalid);
		TestTrue(TEXT("空命中规则应产生 Error"), Result.Errors >= 1);
	}

	{
		UADCharacterDefinition* Definition = NewObject<UADCharacterDefinition>();
		UADInputConfigData* InputConfig = NewObject<UADInputConfigData>(Definition);
		FADAbilityInputBinding DirectBinding;
		DirectBinding.InputAction = NewObject<UInputAction>(InputConfig);
		DirectBinding.InputTag = FGameplayTag::RequestGameplayTag(TEXT("Input.Dodge"));
		DirectBinding.DispatchMode = EADInputDispatchMode::DirectAbility;
		InputConfig->AbilityInputBindings.Add(DirectBinding);
		Definition->InputConfig = InputConfig;

		const FADValidationResult Result = RunValidator(NewObject<UADAssetValidator_CharacterDefinition>(), Definition);
		TestEqual(TEXT("缺 AttributeSet 和 DirectAbility 授予闭环应判定 Invalid"), Result.Result, EDataValidationResult::Invalid);
		TestTrue(TEXT("Definition 注错应产生两个 Error"), Result.Errors >= 2);
	}

	{
		UADCharacterDefinition* Definition = NewObject<UADCharacterDefinition>();
		Definition->AttributeSetClass = UADBaseAttributeSet::StaticClass();
		UADAbilitySet* AbilitySet = NewObject<UADAbilitySet>(Definition);
		FADAbilitySetAbility AbilityEntry;
		AbilityEntry.AbilityClass = UADGameplayAbility_Dodge::StaticClass();
		AbilitySet->Abilities.Add(AbilityEntry);

		FADAbilitySetActionBinding InvalidActionBinding;
		InvalidActionBinding.ActionTag = FGameplayTag::RequestGameplayTag(TEXT("Ability.CommonAttack.1"));
		InvalidActionBinding.AbilityClass = UADGameplayAbility_Dodge::StaticClass();
		AbilitySet->ActionBindings.Add(InvalidActionBinding);
		Definition->AbilitySets.Add(AbilitySet);

		const FADValidationResult Result = RunValidator(NewObject<UADAssetValidator_CharacterDefinition>(), Definition);
		TestEqual(TEXT("动作映射与 AbilityTag 不一致应判定 Invalid"), Result.Result, EDataValidationResult::Invalid);
		TestTrue(TEXT("错误动作映射应产生 Error"), Result.Errors >= 1);
	}

	{
		UADCharacterDefinition* Definition = NewObject<UADCharacterDefinition>();
		Definition->AttributeSetClass = UADBaseAttributeSet::StaticClass();
		UADAbilitySet* AbilitySet = NewObject<UADAbilitySet>(Definition);
		FADAbilitySetAbility JumpEntry;
		JumpEntry.AbilityClass = UADGameplayAbility_Jump::StaticClass();
		AbilitySet->Abilities.Add(JumpEntry);
		FADAbilitySetActionBinding JumpBinding;
		JumpBinding.ActionTag = FGameplayTag::RequestGameplayTag(TEXT("Ability.Jump"));
		JumpBinding.AbilityClass = UADGameplayAbility_Jump::StaticClass();
		AbilitySet->ActionBindings.Add(JumpBinding);
		Definition->AbilitySets.Add(AbilitySet);

		const FADValidationResult Result = RunValidator(NewObject<UADAssetValidator_CharacterDefinition>(), Definition);
		TestEqual(TEXT("Jump 缺少两类 Montage 应判定 Invalid"), Result.Result, EDataValidationResult::Invalid);
		TestTrue(TEXT("Jump 缺少 Montage 应产生 Error"), Result.Errors >= 1);
	}

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
