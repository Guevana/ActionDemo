#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/ADAbilitySystemComponent.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_Dodge.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_AttackBase.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_Jump.h"
#include "AbilitySystem/Abilities/ADAbilityMechanicTypes.h"
#include "AbilitySystem/Data/ADAbilitySet.h"
#include "AbilitySystem/Attributes/ADFeixueAttributeSet.h"
#include "Character/Base/ADCharacterBase.h"
#include "Character/Player/ADPlayerCharacter.h"
#include "Character/Data/ADCharacterDefinition.h"
#include "AbilitySystem/Attributes/ADBaseAttributeSet.h"
#include "Core/Tags/ADGameplayTags.h"
#include "AbilitySystem/Effects/ADGameplayEffect_CombatStyle.h"
#include "AbilitySystem/Effects/ADGameplayEffect_FeixueMechanics.h"
#include "Components/Combat/ADCombatHitTypes.h"
#include "Components/Input/ADAbilityQueueComponent.h"
#include "Engine/World.h"
#include "UI/ADCombatUIViewModel.h"
#include "UI/Data/ADCombatUIConfigData.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FADAbilityMechanicConditionsTest,
	"ActionDemo.AbilitySystem.CharacterMechanicConditions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FADAbilityAvailabilityQueryTest,
	"ActionDemo.AbilitySystem.AbilityAvailabilityQuery",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FADCombatUIViewModelTest,
	"ActionDemo.UI.CombatUIViewModel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FADCombatUIViewModelTest::RunTest(const FString& Parameters)
{
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("ViewModel 测试应能创建 World"), TestWorld))
	{
		return false;
	}

	AADPlayerCharacter* Character = TestWorld->SpawnActor<AADPlayerCharacter>();
	UADAbilitySystemComponent* ASC = Character != nullptr ? Character->GetADAbilitySystemComponent() : nullptr;
	if (!TestNotNull(TEXT("ViewModel 测试需要玩家 ASC"), ASC))
	{
		TestWorld->DestroyWorld(false);
		return false;
	}
	ASC->InitAbilityActorInfo(Character, Character);
	ASC->InitStats(UADFeixueAttributeSet::StaticClass(), nullptr);

	UADCombatUIConfigData* Config = NewObject<UADCombatUIConfigData>();
	const auto AddAttribute = [Config](
		const FName ViewId,
		const TCHAR* DisplayName,
		const FGameplayAttribute Current,
		const FGameplayAttribute Max)
	{
		FADUIAttributeBinding& Binding = Config->Attributes.AddDefaulted_GetRef();
		Binding.ViewId = ViewId;
		Binding.DisplayName = FText::FromString(DisplayName);
		Binding.CurrentAttribute = Current;
		Binding.MaxAttribute = Max;
	};
	AddAttribute(TEXT("Mind"), TEXT("心念"),
		UADFeixueAttributeSet::GetMindAttribute(), UADFeixueAttributeSet::GetMaxMindAttribute());
	AddAttribute(TEXT("Chill"), TEXT("寒意"),
		UADFeixueAttributeSet::GetChillAttribute(), UADFeixueAttributeSet::GetMaxChillAttribute());
	AddAttribute(TEXT("PreHeavyPower"), TEXT("预备重击能量"),
		UADFeixueAttributeSet::GetPreHeavyPowerAttribute(), UADFeixueAttributeSet::GetMaxPreHeavyPowerAttribute());
	AddAttribute(TEXT("HeavyPower"), TEXT("重击能量"),
		UADFeixueAttributeSet::GetHeavyPowerAttribute(), UADFeixueAttributeSet::GetMaxHeavyPowerAttribute());

	const FGameplayTag AbilityTags[] = {
		ADGameplayTags::Ability_CommonAttack_4,
		ADGameplayTags::Ability_StyleSwitch_EnterBurst,
		ADGameplayTags::Ability_StyleSwitch_EnterCommon,
		ADGameplayTags::Ability_BurstSpAttack_2,
		ADGameplayTags::Ability_BurstSpAttack_3,
		ADGameplayTags::Ability_BurstAirSpAttack_2,
		ADGameplayTags::Ability_BurstAirSpAttack_3,
		ADGameplayTags::Ability_BurstAttack_6
	};
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(AbilityTags); ++Index)
	{
		FADUIAbilityBinding& Binding = Config->Abilities.AddDefaulted_GetRef();
		Binding.ViewId = *FString::Printf(TEXT("Ability%d"), Index);
		Binding.DisplayName = FText::FromString(AbilityTags[Index].ToString());
		Binding.ActionTag = AbilityTags[Index];
	}

	UADCombatUIViewModel* ViewModel = NewObject<UADCombatUIViewModel>(Character);
	ViewModel->BindToCharacter(nullptr, Character, Config);
	TArray<FADUIAttributeState> AttributeStates = ViewModel->GetAttributeStates();
	TestEqual(TEXT("应创建四项 Feixue 资源快照"), AttributeStates.Num(), 4);
	TestEqual(TEXT("应创建八项关键 Ability 快照"), ViewModel->GetAbilityStates().Num(), 8);
	TestEqual(TEXT("未授予的 ActionTag 应上浮 NotGranted 阶段"),
		ViewModel->GetAbilityStates()[0].FailureStage,
		EADAbilityAvailabilityFailureStage::NotGranted);
	TestTrue(TEXT("Mind Attribute 应有效"), AttributeStates[0].bIsValid);
	TestEqual(TEXT("Mind 初始最大值应为 300"), AttributeStates[0].MaxValue, 300.0f);

	ASC->SetNumericAttributeBase(UADFeixueAttributeSet::GetMindAttribute(), 150.0f);
	AttributeStates = ViewModel->GetAttributeStates();
	TestEqual(TEXT("Attribute 委托应即时刷新 Mind"), AttributeStates[0].CurrentValue, 150.0f);
	TestEqual(TEXT("Mind 归一化值应为 0.5"), AttributeStates[0].NormalizedValue, 0.5f);
	ASC->SetNumericAttributeBase(UADFeixueAttributeSet::GetMaxMindAttribute(), 0.0f);
	AttributeStates = ViewModel->GetAttributeStates();
	TestEqual(TEXT("Max 为零时归一化值必须安全归零"), AttributeStates[0].NormalizedValue, 0.0f);

	// 预输入观察：Controller 为空时机制快照照常建立，消费广播仍走 QueueComponent。
	UADAbilityQueueComponent* Queue = Character->GetAbilityQueueComponent();
	if (TestNotNull(TEXT("玩家角色应有预输入组件"), Queue))
	{
		int32 ConsumedCount = 0;
		FGameplayTag ConsumedTag;
		uint64 ConsumedRevision = 0;
		Queue->OnBufferedInputConsumed.AddLambda(
			[&ConsumedCount, &ConsumedTag, &ConsumedRevision](const FADBufferedInputSnapshot& Snapshot)
			{
				++ConsumedCount;
				ConsumedTag = Snapshot.InputTag;
				ConsumedRevision = Snapshot.Revision;
			});

		const FADBufferedInputSnapshot Snapshot =
			Queue->BufferInputTag(ADGameplayTags::Input_Attack_Light);
		TestTrue(TEXT("预输入快照应有效"), Snapshot.IsValid());

		TestFalse(TEXT("Revision 不匹配时不得消费预输入"),
			Queue->ConsumeBufferedInputIfRevisionMatches(FADBufferedInputSnapshot()));
		TestEqual(TEXT("消费失败不应广播"), ConsumedCount, 0);

		TestTrue(TEXT("Revision 匹配时应消费成功"),
			Queue->ConsumeBufferedInputIfRevisionMatches(Snapshot));
		TestEqual(TEXT("消费成功应广播一次"), ConsumedCount, 1);
		TestTrue(TEXT("广播的应是同一次按压的 Tag"),
			ConsumedTag.MatchesTagExact(ADGameplayTags::Input_Attack_Light));
		TestEqual(TEXT("广播的应是同一次按压的 Revision"), ConsumedRevision, Snapshot.Revision);
		TestFalse(TEXT("消费后 ViewModel 应看到预输入已清空"),
			ViewModel->GetBufferedInputState().bHasBufferedInput);
	}

	ViewModel->Unbind();
	TestTrue(TEXT("Unbind 后资源快照应清空"), ViewModel->GetAttributeStates().IsEmpty());
	TestTrue(TEXT("Unbind 后 Ability 快照应清空"), ViewModel->GetAbilityStates().IsEmpty());
	ASC->SetNumericAttributeBase(UADFeixueAttributeSet::GetMindAttribute(), 10.0f);

	TestWorld->DestroyWorld(false);
	return true;
}

bool FADAbilityAvailabilityQueryTest::RunTest(const FString& Parameters)
{
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("资格查询测试应能创建 World"), TestWorld))
	{
		return false;
	}

	AADCharacterBase* Character = TestWorld->SpawnActor<AADCharacterBase>();
	UADAbilitySystemComponent* ASC = Character != nullptr ? Character->GetADAbilitySystemComponent() : nullptr;
	if (!TestNotNull(TEXT("资格查询测试需要 ASC"), ASC))
	{
		TestWorld->DestroyWorld(false);
		return false;
	}

	ASC->InitAbilityActorInfo(Character, Character);
	ASC->InitStats(UADFeixueAttributeSet::StaticClass(), nullptr);

	const FADAbilityAvailabilityResult InvalidResult = ASC->QueryAbilityAvailabilityByActionTag(FGameplayTag());
	TestEqual(TEXT("无效 ActionTag 应返回 InvalidRequest"), InvalidResult.FailureStage,
		EADAbilityAvailabilityFailureStage::InvalidRequest);
	const FADAbilityAvailabilityResult NotGrantedResult =
		ASC->QueryAbilityAvailabilityByActionTag(ADGameplayTags::Ability_CommonAttack_4);
	TestEqual(TEXT("未授予 ActionTag 应返回 NotGranted"), NotGrantedResult.FailureStage,
		EADAbilityAvailabilityFailureStage::NotGranted);

	UADGameplayAbility_Dodge* Ability = GetMutableDefault<UADGameplayAbility_Dodge>();
	const FGameplayTag SavedAbilityTag = Ability->AbilityTag;
	const FADAbilityConditionSet SavedConditions = Ability->ActivationConditions;
	const TSubclassOf<UGameplayEffect> SavedCost = Ability->CostGameplayEffectClass;
	Ability->AbilityTag = ADGameplayTags::Ability_CommonAttack_4;
	Ability->ActivationConditions = FADAbilityConditionSet();
	Ability->CostGameplayEffectClass = nullptr;
	ASC->GiveAbility(FGameplayAbilitySpec(Ability, 1));

	FADAbilityAvailabilityResult Result =
		ASC->QueryAbilityAvailabilityByActionTag(ADGameplayTags::Ability_CommonAttack_4);
	TestTrue(TEXT("已授予且无额外条件时基础机制应满足"), Result.bMechanicallyAvailable);

	Ability->ActivationConditions.RequiredExactTags.AddTag(ADGameplayTags::State_Combat_CommonStyle);
	Result = ASC->QueryAbilityAvailabilityByActionTag(ADGameplayTags::Ability_CommonAttack_4);
	TestEqual(TEXT("缺 Required Tag 应在 Activation 阶段拒绝"), Result.FailureStage,
		EADAbilityAvailabilityFailureStage::ActivationRejected);
	ASC->AddLooseGameplayTag(ADGameplayTags::State_Combat_CommonStyle);
	Result = ASC->QueryAbilityAvailabilityByActionTag(ADGameplayTags::Ability_CommonAttack_4);
	TestTrue(TEXT("补齐 Required Tag 后应通过"), Result.bMechanicallyAvailable);

	Ability->CostGameplayEffectClass = UADGameplayEffect_FeixueMindCost300::StaticClass();
	ASC->SetNumericAttributeBase(UADFeixueAttributeSet::GetMindAttribute(), 299.0f);
	const float MindBeforeQuery = ASC->GetNumericAttribute(UADFeixueAttributeSet::GetMindAttribute());
	Result = ASC->QueryAbilityAvailabilityByActionTag(ADGameplayTags::Ability_CommonAttack_4);
	TestEqual(TEXT("Cost 不足应在 Commit 阶段拒绝"), Result.FailureStage,
		EADAbilityAvailabilityFailureStage::CommitRejected);
	TestEqual(TEXT("只读查询不得消耗 Attribute"),
		ASC->GetNumericAttribute(UADFeixueAttributeSet::GetMindAttribute()), MindBeforeQuery);
	ASC->SetNumericAttributeBase(UADFeixueAttributeSet::GetMindAttribute(), 300.0f);
	Result = ASC->QueryAbilityAvailabilityByActionTag(ADGameplayTags::Ability_CommonAttack_4);
	TestTrue(TEXT("Cost 足够后应通过 Commit 预检"), Result.bMechanicallyAvailable);
	TestEqual(TEXT("通过查询仍不得消耗 Attribute"),
		ASC->GetNumericAttribute(UADFeixueAttributeSet::GetMindAttribute()), 300.0f);

	Ability->AbilityTag = SavedAbilityTag;
	Ability->ActivationConditions = SavedConditions;
	Ability->CostGameplayEffectClass = SavedCost;
	TestWorld->DestroyWorld(false);
	return true;
}

bool FADAbilityMechanicConditionsTest::RunTest(const FString& Parameters)
{
	FADAbilityAttributeCondition Comparison;
	Comparison.Threshold = 300.0f;
	Comparison.Comparison = EADAttributeComparison::Less;
	TestTrue(TEXT("Less 应接受 299"), Comparison.IsSatisfied(299.0f));
	Comparison.Comparison = EADAttributeComparison::LessOrEqual;
	TestTrue(TEXT("LessOrEqual 应接受边界 300"), Comparison.IsSatisfied(300.0f));
	Comparison.Comparison = EADAttributeComparison::Equal;
	TestTrue(TEXT("Equal 应接受容差内数值"), Comparison.IsSatisfied(300.0f + KINDA_SMALL_NUMBER * 0.5f));
	Comparison.Comparison = EADAttributeComparison::GreaterOrEqual;
	TestFalse(TEXT("GreaterOrEqual 应拒绝 299"), Comparison.IsSatisfied(299.0f));
	TestTrue(TEXT("GreaterOrEqual 应接受边界 300"), Comparison.IsSatisfied(300.0f));
	Comparison.Comparison = EADAttributeComparison::Greater;
	TestTrue(TEXT("Greater 应接受 301"), Comparison.IsSatisfied(301.0f));

	UADFeixueAttributeSet* StandaloneAttributes = NewObject<UADFeixueAttributeSet>();
	TestEqual(TEXT("Feixue 默认 MaxMind 为 300"), StandaloneAttributes->GetMaxMind(), 300.0f);
	TestEqual(TEXT("Feixue 默认 Mind 为 0"), StandaloneAttributes->GetMind(), 0.0f);
	TestEqual(TEXT("Feixue 默认 MaxChill 为 300"), StandaloneAttributes->GetMaxChill(), 300.0f);
	TestEqual(TEXT("Feixue 默认 Chill 为 0"), StandaloneAttributes->GetChill(), 0.0f);
	TestEqual(TEXT("Feixue 默认 MaxPreHeavyPower 为 3"), StandaloneAttributes->GetMaxPreHeavyPower(), 3.0f);
	TestEqual(TEXT("Feixue 默认 PreHeavyPower 为 0"), StandaloneAttributes->GetPreHeavyPower(), 0.0f);
	TestEqual(TEXT("Feixue 默认 MaxHeavyPower 为 3"), StandaloneAttributes->GetMaxHeavyPower(), 3.0f);
	TestEqual(TEXT("Feixue 默认 HeavyPower 为 0"), StandaloneAttributes->GetHeavyPower(), 0.0f);
	float ClampedMind = 500.0f;
	StandaloneAttributes->PreAttributeChange(UADFeixueAttributeSet::GetMindAttribute(), ClampedMind);
	TestEqual(TEXT("Mind 预修改应钳制到 MaxMind"), ClampedMind, 300.0f);

	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("应能创建角色机制测试 World"), TestWorld))
	{
		return false;
	}
	AADCharacterBase* Character = TestWorld->SpawnActor<AADCharacterBase>();
	UADAbilitySystemComponent* ASC = Character != nullptr ? Character->GetADAbilitySystemComponent() : nullptr;
	if (!TestNotNull(TEXT("角色机制测试需要 ASC"), ASC))
	{
		TestWorld->DestroyWorld(false);
		return false;
	}
	ASC->InitAbilityActorInfo(Character, Character);
	ASC->InitStats(UADFeixueAttributeSet::StaticClass(), nullptr);

	FADAbilityConditionSet Conditions;
	Conditions.RequiredExactTags.AddTag(ADGameplayTags::State_Combat_CommonStyle);
	FGameplayTagContainer RelevantTags;
	TestFalse(TEXT("缺 CommonStyle 时精确标签条件应拒绝"), Conditions.Evaluate(ASC, &RelevantTags));
	TestTrue(TEXT("标签拒绝应返回对应失败标签"), RelevantTags.HasTagExact(ADGameplayTags::Ability_ActivateFail_Requirement_Tag));
	ASC->AddLooseGameplayTag(ADGameplayTags::State_Combat_CommonStyle);
	TestTrue(TEXT("精确持有 CommonStyle 后应通过"), Conditions.Evaluate(ASC));

	FADAbilityAttributeCondition MindCondition;
	MindCondition.Attribute = UADFeixueAttributeSet::GetMindAttribute();
	MindCondition.Comparison = EADAttributeComparison::GreaterOrEqual;
	MindCondition.Threshold = 300.0f;
	Conditions.AttributeConditions.Add(MindCondition);
	ASC->SetNumericAttributeBase(UADFeixueAttributeSet::GetMindAttribute(), 299.0f);
	RelevantTags.Reset();
	TestFalse(TEXT("Mind=299 时资源条件应拒绝"), Conditions.Evaluate(ASC, &RelevantTags));
	TestTrue(TEXT("资源拒绝应返回 Attribute 失败标签"), RelevantTags.HasTagExact(ADGameplayTags::Ability_ActivateFail_Requirement_Attribute));
	ASC->SetNumericAttributeBase(UADFeixueAttributeSet::GetMindAttribute(), 300.0f);
	TestTrue(TEXT("Mind=300 时资源条件应通过"), Conditions.Evaluate(ASC));
	FGameplayEffectContextHandle EffectContext = ASC->MakeEffectContext();
	const UGameplayEffect* CostEffect = GetDefault<UADGameplayEffect_FeixueMindCost300>();
	ASC->SetNumericAttributeBase(UADFeixueAttributeSet::GetMindAttribute(), 299.0f);
	TestFalse(TEXT("Mind=299 时标准 Cost GE 应拒绝"), ASC->CanApplyAttributeModifiers(CostEffect, 1.0f, EffectContext));
	ASC->SetNumericAttributeBase(UADFeixueAttributeSet::GetMindAttribute(), 300.0f);
	TestTrue(TEXT("Mind=300 时标准 Cost GE 应允许"), ASC->CanApplyAttributeModifiers(CostEffect, 1.0f, EffectContext));

	Conditions.RequiredActiveEffects.Add(UADGameplayEffect_CommonStyle::StaticClass());
	Conditions.RequiredActiveEffects.Add(UADGameplayEffect_BurstStyle::StaticClass());
	Conditions.RequiredEffectMatchMode = EADRequiredEffectMatchMode::Any;
	RelevantTags.Reset();
	TestFalse(TEXT("缺 Required Active GE 时应拒绝"), Conditions.Evaluate(ASC, &RelevantTags));
	TestTrue(TEXT("GE 拒绝应返回 Effect 失败标签"), RelevantTags.HasTagExact(ADGameplayTags::Ability_ActivateFail_Requirement_Effect));

	const FGameplayEffectSpecHandle CommonStyleSpec = ASC->MakeOutgoingSpec(
		UADGameplayEffect_CommonStyle::StaticClass(), 1.0f, EffectContext);
	ASC->ApplyGameplayEffectSpecToSelf(*CommonStyleSpec.Data.Get());
	TestTrue(TEXT("Required Active GE Any 模式命中一个即可通过"), Conditions.Evaluate(ASC));
	Conditions.RequiredEffectMatchMode = EADRequiredEffectMatchMode::All;
	TestFalse(TEXT("Required Active GE All 模式缺一个应拒绝"), Conditions.Evaluate(ASC));
	Conditions.RequiredActiveEffects.SetNum(1);
	Conditions.BlockedActiveEffects.Add(UADGameplayEffect_CommonStyle::StaticClass());
	TestFalse(TEXT("存在 Blocked Active GE 时应拒绝"), Conditions.Evaluate(ASC));

	ASC->SetNumericAttributeBase(UADFeixueAttributeSet::GetMindAttribute(), 0.0f);
	const FGameplayEffectSpecHandle BonusWindowSpec = ASC->MakeOutgoingSpec(
		UADGameplayEffect_FeixueCommonAttack3BonusWindow::StaticClass(), 1.0f, EffectContext);
	ASC->ApplyGameplayEffectSpecToSelf(*BonusWindowSpec.Data.Get());
	ASC->ApplyGameplayEffectSpecToSelf(*BonusWindowSpec.Data.Get());
	TestTrue(TEXT("重复授予加成窗口应保持 ReadyTag"),
		ASC->HasMatchingGameplayTag(ADGameplayTags::Status_Mechanic_Feixue_CommonAttack3BonusReady));

	UADGameplayAbility_Dodge* MechanicAbility = GetMutableDefault<UADGameplayAbility_Dodge>();
	const TArray<FADAbilitySuccessfulEndRule> SavedCommitRules = MechanicAbility->SuccessfulCommitRules;
	const TArray<FADAbilitySuccessfulEndRule> SavedRules = MechanicAbility->SuccessfulEndRules;
	MechanicAbility->SuccessfulCommitRules.Reset();
	MechanicAbility->SuccessfulEndRules.Reset();
	FADAbilitySuccessfulEndRule CommitGainRule;
	CommitGainRule.EffectsToApply.Add(UADGameplayEffect_FeixueMindGain100::StaticClass());
	MechanicAbility->SuccessfulCommitRules.Add(CommitGainRule);
	FADAbilitySuccessfulEndRule BaseGainRule;
	BaseGainRule.EffectsToApply.Add(UADGameplayEffect_FeixueMindGain100::StaticClass());
	MechanicAbility->SuccessfulEndRules.Add(BaseGainRule);
	FADAbilitySuccessfulEndRule BonusGainRule;
	BonusGainRule.Conditions.RequiredActiveEffects.Add(UADGameplayEffect_FeixueCommonAttack3BonusWindow::StaticClass());
	BonusGainRule.EffectsToRemove.Add(UADGameplayEffect_FeixueCommonAttack3BonusWindow::StaticClass());
	BonusGainRule.EffectsToApply.Add(UADGameplayEffect_FeixueMindGain100::StaticClass());
	MechanicAbility->SuccessfulEndRules.Add(BonusGainRule);
	FGameplayAbilityActorInfo ActorInfo;
	ActorInfo.InitFromActor(Character, Character, ASC);
	ASC->SetNumericAttributeBase(UADFeixueAttributeSet::GetMindAttribute(), 0.0f);
	const FGameplayAbilitySpecHandle CommitHandle = ASC->GiveAbility(FGameplayAbilitySpec(MechanicAbility, 1));
	MechanicAbility->bSuccessfulCommitRulesApplied = false;
	TestTrue(TEXT("有效 Ability Commit 应成功"), MechanicAbility->CommitAbility(
		CommitHandle, &ActorInfo, FGameplayAbilityActivationInfo()));
	TestEqual(TEXT("Commit 成功后应立即执行释放成功规则"),
		ASC->GetNumericAttribute(UADFeixueAttributeSet::GetMindAttribute()), 100.0f);
	TestTrue(TEXT("同次激活重复 Commit 仍可由引擎处理"), MechanicAbility->CommitAbility(
		CommitHandle, &ActorInfo, FGameplayAbilityActivationInfo()));
	TestEqual(TEXT("释放成功规则每次激活只能执行一次"),
		ASC->GetNumericAttribute(UADFeixueAttributeSet::GetMindAttribute()), 100.0f);
	MechanicAbility->bSuccessfulCommitRulesApplied = false;
	AddExpectedMessagePlain(TEXT("UGameplayAbility::CommitCheck provided an invalid handle"), ELogVerbosity::Warning);
	TestFalse(TEXT("无效 Handle 的 Commit 应失败"), MechanicAbility->CommitAbility(
		FGameplayAbilitySpecHandle(), &ActorInfo, FGameplayAbilityActivationInfo()));
	TestEqual(TEXT("Commit 失败不得执行释放成功规则"),
		ASC->GetNumericAttribute(UADFeixueAttributeSet::GetMindAttribute()), 100.0f);

	ASC->SetNumericAttributeBase(UADFeixueAttributeSet::GetMindAttribute(), 0.0f);
	MechanicAbility->ApplySuccessfulEndRules(&ActorInfo);
	TestEqual(TEXT("带加成窗口的 CommonAttack_3 规则应获得 200 心念"),
		ASC->GetNumericAttribute(UADFeixueAttributeSet::GetMindAttribute()), 200.0f);
	TestFalse(TEXT("成功规则应消费加成窗口"),
		ASC->HasMatchingGameplayTag(ADGameplayTags::Status_Mechanic_Feixue_CommonAttack3BonusReady));
	MechanicAbility->SuccessfulCommitRules = SavedCommitRules;
	MechanicAbility->SuccessfulEndRules = SavedRules;
	MechanicAbility->bSuccessfulCommitRulesApplied = false;

	const FGameplayEffectSpecHandle GainSpec = ASC->MakeOutgoingSpec(
		UADGameplayEffect_FeixueMindGain100::StaticClass(), 1.0f, EffectContext);
	ASC->ApplyGameplayEffectSpecToSelf(*GainSpec.Data.Get());
	ASC->ApplyGameplayEffectSpecToSelf(*GainSpec.Data.Get());
	TestEqual(TEXT("心念多次增加仍应钳制到 300"),
		ASC->GetNumericAttribute(UADFeixueAttributeSet::GetMindAttribute()), 300.0f);
	const FGameplayEffectSpecHandle CostSpec = ASC->MakeOutgoingSpec(
		UADGameplayEffect_FeixueMindCost300::StaticClass(), 1.0f, EffectContext);
	ASC->ApplyGameplayEffectSpecToSelf(*CostSpec.Data.Get());
	TestEqual(TEXT("重击 Cost GE 应把 300 心念扣到 0"),
		ASC->GetNumericAttribute(UADFeixueAttributeSet::GetMindAttribute()), 0.0f);

	const auto ApplyEffectToSelf = [ASC, &EffectContext](const TSubclassOf<UGameplayEffect> EffectClass)
	{
		const FGameplayEffectSpecHandle Spec = ASC->MakeOutgoingSpec(EffectClass, 1.0f, EffectContext);
		ASC->ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
	};
	ASC->SetNumericAttributeBase(UADFeixueAttributeSet::GetChillAttribute(), 290.0f);
	ApplyEffectToSelf(UADGameplayEffect_FeixueChillGain50::StaticClass());
	TestEqual(TEXT("寒意增加应钳制到 300"), ASC->GetNumericAttribute(UADFeixueAttributeSet::GetChillAttribute()), 300.0f);
	const UGameplayEffect* ChillCostEffect = GetDefault<UADGameplayEffect_FeixueChillCost100>();
	ASC->SetNumericAttributeBase(UADFeixueAttributeSet::GetChillAttribute(), 99.0f);
	TestFalse(TEXT("Chill=99 时 Sp 标准 Cost GE 应拒绝"), ASC->CanApplyAttributeModifiers(ChillCostEffect, 1.0f, EffectContext));
	ASC->SetNumericAttributeBase(UADFeixueAttributeSet::GetChillAttribute(), 100.0f);
	TestTrue(TEXT("Chill=100 时 Sp 标准 Cost GE 应允许"), ASC->CanApplyAttributeModifiers(ChillCostEffect, 1.0f, EffectContext));
	FADAbilityConditionSet SpStanceConditions;
	FADAbilityAttributeCondition SpStanceChillCondition;
	SpStanceChillCondition.Attribute = UADFeixueAttributeSet::GetChillAttribute();
	SpStanceChillCondition.Comparison = EADAttributeComparison::GreaterOrEqual;
	SpStanceChillCondition.Threshold = 100.0f;
	SpStanceConditions.AttributeConditions.Add(SpStanceChillCondition);
	ASC->SetNumericAttributeBase(UADFeixueAttributeSet::GetChillAttribute(), 99.0f);
	TestFalse(TEXT("Chill=99 时 Sp 第一段架势条件应拒绝"), SpStanceConditions.Evaluate(ASC));
	ASC->SetNumericAttributeBase(UADFeixueAttributeSet::GetChillAttribute(), 100.0f);
	TestTrue(TEXT("Chill=100 时 Sp 第一段架势条件应通过"), SpStanceConditions.Evaluate(ASC));
	FADAbilityConditionSet DodgeCancelConditions;
	FADAbilityAttributeCondition DodgeCancelChillCondition;
	DodgeCancelChillCondition.Attribute = UADFeixueAttributeSet::GetChillAttribute();
	DodgeCancelChillCondition.Comparison = EADAttributeComparison::Less;
	DodgeCancelChillCondition.Threshold = 100.0f;
	DodgeCancelConditions.AttributeConditions.Add(DodgeCancelChillCondition);
	ASC->SetNumericAttributeBase(UADFeixueAttributeSet::GetChillAttribute(), 99.0f);
	TestTrue(TEXT("Chill=99 时 Dodge 取消机制条件应通过"), DodgeCancelConditions.Evaluate(ASC));
	ASC->SetNumericAttributeBase(UADFeixueAttributeSet::GetChillAttribute(), 100.0f);
	TestFalse(TEXT("Chill=100 时 Dodge 取消机制条件应拒绝"), DodgeCancelConditions.Evaluate(ASC));
	ASC->SetNumericAttributeBase(UADFeixueAttributeSet::GetChillAttribute(), 300.0f);
	TestFalse(TEXT("Chill=300 时 Dodge 取消机制条件应拒绝"), DodgeCancelConditions.Evaluate(ASC));
	ASC->SetNumericAttributeBase(UADFeixueAttributeSet::GetChillAttribute(), 100.0f);
	ApplyEffectToSelf(UADGameplayEffect_FeixueChillCost100::StaticClass());
	TestEqual(TEXT("Sp Cost GE 应消耗 100 寒意"), ASC->GetNumericAttribute(UADFeixueAttributeSet::GetChillAttribute()), 0.0f);

	ASC->SetNumericAttributeBase(UADFeixueAttributeSet::GetPreHeavyPowerAttribute(), 0.0f);
	ASC->SetNumericAttributeBase(UADFeixueAttributeSet::GetHeavyPowerAttribute(), 0.0f);
	ApplyEffectToSelf(UADGameplayEffect_FeixuePreHeavyPowerGain3::StaticClass());
	TestEqual(TEXT("进入 Burst 应获得 3 点 PreHeavyPower"), ASC->GetNumericAttribute(UADFeixueAttributeSet::GetPreHeavyPowerAttribute()), 3.0f);
	FADAbilitySuccessfulEndRule TransferRule;
	FADAbilityAttributeCondition HasPreHeavyPower;
	HasPreHeavyPower.Attribute = UADFeixueAttributeSet::GetPreHeavyPowerAttribute();
	HasPreHeavyPower.Comparison = EADAttributeComparison::GreaterOrEqual;
	HasPreHeavyPower.Threshold = 1.0f;
	TransferRule.Conditions.AttributeConditions.Add(HasPreHeavyPower);
	TransferRule.EffectsToApply.Add(UADGameplayEffect_FeixuePreHeavyPowerCost1::StaticClass());
	TransferRule.EffectsToApply.Add(UADGameplayEffect_FeixueHeavyPowerGain1::StaticClass());
	MechanicAbility->ApplyMechanicRules({TransferRule}, &ActorInfo);
	TestEqual(TEXT("Sp 第二/三段成功应消耗 1 点 PreHeavyPower"), ASC->GetNumericAttribute(UADFeixueAttributeSet::GetPreHeavyPowerAttribute()), 2.0f);
	TestEqual(TEXT("Sp 第二/三段成功应获得 1 点 HeavyPower"), ASC->GetNumericAttribute(UADFeixueAttributeSet::GetHeavyPowerAttribute()), 1.0f);
	ASC->SetNumericAttributeBase(UADFeixueAttributeSet::GetPreHeavyPowerAttribute(), 0.0f);
	MechanicAbility->ApplyMechanicRules({TransferRule}, &ActorInfo);
	TestEqual(TEXT("无 PreHeavyPower 时不得继续获得 HeavyPower"), ASC->GetNumericAttribute(UADFeixueAttributeSet::GetHeavyPowerAttribute()), 1.0f);
	ASC->SetNumericAttributeBase(UADFeixueAttributeSet::GetHeavyPowerAttribute(), 2.0f);
	ApplyEffectToSelf(UADGameplayEffect_FeixueHeavyPowerGain1::StaticClass());
	ApplyEffectToSelf(UADGameplayEffect_FeixueHeavyPowerGain1::StaticClass());
	TestEqual(TEXT("HeavyPower 应钳制到 3"), ASC->GetNumericAttribute(UADFeixueAttributeSet::GetHeavyPowerAttribute()), 3.0f);
	const UGameplayEffect* HeavyCostEffect = GetDefault<UADGameplayEffect_FeixueHeavyPowerCost3>();
	ASC->SetNumericAttributeBase(UADFeixueAttributeSet::GetHeavyPowerAttribute(), 2.0f);
	TestFalse(TEXT("HeavyPower=2 时切出 Burst Cost 应拒绝"), ASC->CanApplyAttributeModifiers(HeavyCostEffect, 1.0f, EffectContext));
	ASC->SetNumericAttributeBase(UADFeixueAttributeSet::GetHeavyPowerAttribute(), 3.0f);
	TestTrue(TEXT("HeavyPower=3 时切出 Burst Cost 应允许"), ASC->CanApplyAttributeModifiers(HeavyCostEffect, 1.0f, EffectContext));

	UADGameplayAbility_AttackBase* AttackAbility = GetMutableDefault<UADGameplayAbility_AttackBase>();
	const FGameplayTag SavedAttackTag = AttackAbility->AbilityTag;
	const int32 SavedActionSerial = AttackAbility->RegisteredActionSerial;
	const int32 SavedSuccessfulHitRulesAppliedActionSerial = AttackAbility->SuccessfulHitRulesAppliedActionSerial;
	const bool bSavedCombatStateRegistered = AttackAbility->bCombatStateRegistered;
	AttackAbility->AbilityTag = ADGameplayTags::Ability_BurstAttack_1;
	AttackAbility->RegisteredActionSerial = 42;
	AttackAbility->bCombatStateRegistered = true;
	AADCharacterBase* TargetCharacter = TestWorld->SpawnActor<AADCharacterBase>();
	FADCombatHitEventData HitData;
	HitData.InstigatorCharacter = Character;
	HitData.TargetCharacter = TargetCharacter;
	HitData.SourceActionTag = ADGameplayTags::Ability_BurstAttack_1;
	HitData.SourceActionSerial = 42;
	TestTrue(TEXT("来源、Tag 与 Serial 一致的命中应匹配"), AttackAbility->IsMatchingSuccessfulHit(HitData, Character));
	HitData.SourceActionSerial = 41;
	TestFalse(TEXT("旧 Action Serial 的迟到命中不得匹配"), AttackAbility->IsMatchingSuccessfulHit(HitData, Character));
	HitData.SourceActionSerial = 42;
	HitData.SourceActionTag = ADGameplayTags::Ability_BurstAttack_2;
	TestFalse(TEXT("其他动作 Tag 的命中不得匹配"), AttackAbility->IsMatchingSuccessfulHit(HitData, Character));
	AttackAbility->SuccessfulHitRulesAppliedActionSerial = INDEX_NONE;
	TestTrue(TEXT("同一动作首次有效命中应领取命中规则结算权"), AttackAbility->TryClaimSuccessfulHitRulesForCurrentAction());
	TestFalse(TEXT("同一 Action Serial 的后续命中不得重复结算命中规则"), AttackAbility->TryClaimSuccessfulHitRulesForCurrentAction());
	AttackAbility->RegisteredActionSerial = 43;
	TestTrue(TEXT("新 Action Serial 应允许再次结算命中规则"), AttackAbility->TryClaimSuccessfulHitRulesForCurrentAction());
	AttackAbility->AbilityTag = SavedAttackTag;
	AttackAbility->RegisteredActionSerial = SavedActionSerial;
	AttackAbility->SuccessfulHitRulesAppliedActionSerial = SavedSuccessfulHitRulesAppliedActionSerial;
	AttackAbility->bCombatStateRegistered = bSavedCombatStateRegistered;

	FADAbilityConditionSet InvalidConditions;
	InvalidConditions.AttributeConditions.AddDefaulted();
	FString ConfigurationError;
	TestFalse(TEXT("空 GameplayAttribute 配置应无效"), InvalidConditions.HasValidConfiguration(&ConfigurationError));
	TestFalse(TEXT("无效配置应提供诊断"), ConfigurationError.IsEmpty());

	TestWorld->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FADDodgeMontageSelectionTest,
	"ActionDemo.AbilitySystem.DodgeMontageSelection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FADDodgeMontageSelectionTest::RunTest(const FString& Parameters)
{
	const FVector PendingDirection = UADGameplayAbility_Dodge::ResolveDodgeInputDirection(
		FVector(3.0f, 4.0f, 7.0f),
		FVector(-1.0f, 0.0f, 0.0f));
	TestTrue(
		TEXT("当前帧 Pending 输入有效时应优先使用并归一化水平分量"),
		PendingDirection.Equals(FVector(0.6f, 0.8f, 0.0f)));

	const FVector LastDirection = UADGameplayAbility_Dodge::ResolveDodgeInputDirection(
		FVector::ZeroVector,
		FVector(0.0f, -5.0f, 2.0f));
	TestTrue(
		TEXT("Pending 输入已被移动组件消费时应回退到 LastMovementInputVector"),
		LastDirection.Equals(FVector(0.0f, -1.0f, 0.0f)));
	TestTrue(
		TEXT("当前与上一移动输入都为空时应保持零向量"),
		UADGameplayAbility_Dodge::ResolveDodgeInputDirection(FVector::ZeroVector, FVector::ZeroVector).IsNearlyZero());

	TestEqual(
		TEXT("有移动输入的普通闪避应选择前向 Montage"),
		UADGameplayAbility_Dodge::ResolveDodgeMontageType(true, false),
		EADDodgeMontageType::NormalForward);
	TestEqual(
		TEXT("无移动输入的普通闪避应选择后向 Montage"),
		UADGameplayAbility_Dodge::ResolveDodgeMontageType(false, false),
		EADDodgeMontageType::NormalBackward);
	TestEqual(
		TEXT("有移动输入的完美闪避应选择前向 Montage"),
		UADGameplayAbility_Dodge::ResolveDodgeMontageType(true, true),
		EADDodgeMontageType::PerfectForward);
	TestEqual(
		TEXT("无移动输入的完美闪避应选择后向 Montage"),
		UADGameplayAbility_Dodge::ResolveDodgeMontageType(false, true),
		EADDodgeMontageType::PerfectBackward);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FADJumpMontageSelectionTest,
	"ActionDemo.AbilitySystem.JumpMontageSelection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FADJumpMontageSelectionTest::RunTest(const FString& Parameters)
{
	FGameplayTagContainer OwnedTags;
	OwnedTags.AddTag(ADGameplayTags::State_Sprint);
	TestTrue(
		TEXT("持有默认 State.Sprint 标签应选择前跳 Montage"),
		UADGameplayAbility_Jump::ResolveJumpMontageType(OwnedTags, ADGameplayTags::State_Sprint)
			== EADJumpMontageType::Forward);

	OwnedTags.Reset();
	TestEqual(
		TEXT("未持有配置标签应选择原地跳 Montage"),
		UADGameplayAbility_Jump::ResolveJumpMontageType(OwnedTags, ADGameplayTags::State_Sprint),
		EADJumpMontageType::Standing);

	OwnedTags.AddTag(ADGameplayTags::Ability_Jump);
	TestEqual(
		TEXT("可配置标签被角色精确持有时应选择前跳 Montage"),
		UADGameplayAbility_Jump::ResolveJumpMontageType(OwnedTags, ADGameplayTags::Ability_Jump),
		EADJumpMontageType::Forward);
	TestEqual(
		TEXT("未配置所需标签时应安全回退原地跳 Montage"),
		UADGameplayAbility_Jump::ResolveJumpMontageType(OwnedTags, FGameplayTag()),
		EADJumpMontageType::Standing);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FADAbilitySetGrantAndRevokeTest,
	"ActionDemo.AbilitySystem.AbilitySetGrantAndRevoke",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FADAbilitySetGrantAndRevokeTest::RunTest(const FString& Parameters)
{
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("应能创建测试 World"), TestWorld))
	{
		return false;
	}

	AADCharacterBase* Character = TestWorld->SpawnActor<AADCharacterBase>();
	if (!TestNotNull(TEXT("应能生成测试角色"), Character))
	{
		TestWorld->DestroyWorld(false);
		return false;
	}

	UADAbilitySystemComponent* AbilitySystemComponent = Character->GetADAbilitySystemComponent();
	AbilitySystemComponent->InitAbilityActorInfo(Character, Character);
	UADAbilitySet* AbilitySet = NewObject<UADAbilitySet>();
	FADAbilitySetAbility AbilityEntry;
	AbilityEntry.AbilityClass = UADGameplayAbility_Dodge::StaticClass();
	AbilitySet->Abilities.Add(AbilityEntry);

	FADAbilitySetGrantedHandles GrantedHandles;
	AbilitySet->GiveToAbilitySystem(AbilitySystemComponent, GrantedHandles, Character);
	TestFalse(TEXT("授予后应保存可回收句柄"), GrantedHandles.IsEmpty());
	TestEqual(TEXT("ASC 应获得一项 Ability"), AbilitySystemComponent->GetActivatableAbilities().Num(), 1);

	GrantedHandles.TakeFromAbilitySystem(AbilitySystemComponent);
	TestTrue(TEXT("回收后句柄集合应清空"), GrantedHandles.IsEmpty());
	TestEqual(TEXT("回收后 ASC 不应保留 Ability"), AbilitySystemComponent->GetActivatableAbilities().Num(), 0);

	// 二次回收必须安全，保证 EndPlay/显式反装配重复进入时幂等。
	GrantedHandles.TakeFromAbilitySystem(AbilitySystemComponent);
	TestTrue(TEXT("重复回收应保持空集合"), GrantedHandles.IsEmpty());

	TestWorld->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FADCharacterDefinitionAssemblyTest,
	"ActionDemo.Character.CharacterDefinitionAssembly",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FADCharacterDefinitionAssemblyTest::RunTest(const FString& Parameters)
{
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("应能创建 Definition 装配测试 World"), TestWorld))
	{
		return false;
	}

	AADCharacterBase* Character = TestWorld->SpawnActor<AADCharacterBase>();
	if (!TestNotNull(TEXT("应能生成 Definition 装配测试角色"), Character))
	{
		TestWorld->DestroyWorld(false);
		return false;
	}

	UADAbilitySet* AbilitySet = NewObject<UADAbilitySet>();
	FADAbilitySetAbility AbilityEntry;
	AbilityEntry.AbilityClass = UADGameplayAbility_Dodge::StaticClass();
	AbilitySet->Abilities.Add(AbilityEntry);

	UADCharacterDefinition* Definition = NewObject<UADCharacterDefinition>();
	Definition->AttributeSetClass = UADBaseAttributeSet::StaticClass();
	Definition->AbilitySets.Add(AbilitySet);

	// 真实路径由 PreInitializeComponents 调用；测试在受控 World 中显式执行同一阶段。
	Character->CharacterDefinition = Definition;
	Character->ConfigureCharacterDefinitionBeforeBeginPlay();
	Character->InitializeAbilityActorInfo();
	Character->AssembleCharacterDefinition();

	UADAbilitySystemComponent* AbilitySystemComponent = Character->GetADAbilitySystemComponent();
	TestTrue(TEXT("Definition 授予后应进入已装配状态"), Character->IsCharacterDefinitionAssembled());
	TestEqual(TEXT("Definition 应通过 AbilitySet 授予一项 Ability"), AbilitySystemComponent->GetActivatableAbilities().Num(), 1);

	Character->DeassembleCharacterDefinition();
	TestFalse(TEXT("反装配后应离开已装配状态"), Character->IsCharacterDefinitionAssembled());
	TestEqual(TEXT("反装配后不应残留 Ability"), AbilitySystemComponent->GetActivatableAbilities().Num(), 0);

	// 新实例的重生/显式重装路径必须稳定，不得累计重复 Spec。
	Character->AssembleCharacterDefinition();
	TestEqual(TEXT("再次装配只能授予一次 Ability"), AbilitySystemComponent->GetActivatableAbilities().Num(), 1);
	Character->DeassembleCharacterDefinition();

	TestWorld->DestroyWorld(false);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
