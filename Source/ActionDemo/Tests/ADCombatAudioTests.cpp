// 战斗音频纯逻辑自动化测试：不依赖 PIE/世界音频设备，覆盖事件解析、随机变体去重、
// 缺失配置安全失败、播放模式解析与命中强度映射。

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Components/Combat/ADDefenseComponent.h"
#include "Animation/Notifies/ADAnimNotifyState_HitDetection.h"

#include "Components/Audio/ADCombatAudioComponent.h"
#include "Components/Audio/ADCombatAudioProfile.h"

#include "AbilitySystem/ADAbilitySystemComponent.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_AttackBase.h"
#include "AbilitySystem/Data/ADCombatActionData.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/ActiveMontageInstanceScope.h"
#include "Animation/AnimNotifyQueue.h"
#include "Character/Base/ADCharacterBase.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/Tags/ADGameplayTags.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Animation/Notifies/ADAnimNotify_CombatAudio.h"
#include "GameplayTagContainer.h"
#include "Misc/ScopeExit.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundAttenuation.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FADCombatAudioVariantSelectionTest,
	"ActionDemo.Audio.CombatAudioProfile.VariantSelection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FADCombatAudioVariantSelectionTest::RunTest(const FString& Parameters)
{
	int32 OutIndex = INDEX_NONE;
	TestFalse(TEXT("零变体应选择失败"), UADCombatAudioProfile::SelectVariantIndex(0, INDEX_NONE, OutIndex));
	TestEqual(TEXT("零变体应返回无效下标"), OutIndex, INDEX_NONE);

	TestTrue(TEXT("单变体应选择成功"), UADCombatAudioProfile::SelectVariantIndex(1, INDEX_NONE, OutIndex));
	TestEqual(TEXT("单变体应返回 0"), OutIndex, 0);

	for (int32 LastIndex : {0, 1})
	{
		TestTrue(TEXT("双变体选择成功"), UADCombatAudioProfile::SelectVariantIndex(2, LastIndex, OutIndex));
		TestEqual(TEXT("双变体应只剩未使用的下标"), OutIndex, 1 - LastIndex);
	}

	// 多变体：多次随机都不应返回上一次选中的下标。
	for (int32 VariantCount = 2; VariantCount <= 6; ++VariantCount)
	{
		int32 Last = INDEX_NONE;
		for (int32 Iteration = 0; Iteration < 200; ++Iteration)
		{
			int32 Selected = INDEX_NONE;
			TestTrue(FString::Printf(TEXT("%d 变体应选择成功"), VariantCount),
				UADCombatAudioProfile::SelectVariantIndex(VariantCount, Last, Selected));
			if (Selected == Last)
			{
				AddError(FString::Printf(TEXT("%d 变体连续两次选中同一变体 %d"), VariantCount, Selected));
				break;
			}
			TestTrue(TEXT("变体下标应在范围内"), Selected >= 0 && Selected < VariantCount);
			Last = Selected;
		}
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FADCombatAudioProfileEventLookupTest,
	"ActionDemo.Audio.CombatAudioProfile.EventLookup",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FADCombatAudioProfileEventLookupTest::RunTest(const FString& Parameters)
{
	UADCombatAudioProfile* Profile = NewObject<UADCombatAudioProfile>();
	FADCombatAudioEvent& Swing = Profile->Events.AddDefaulted_GetRef();
	Swing.EventId = TEXT("Feixue_Attack01");
	Swing.Variants.Add(nullptr);

	const FADCombatAudioEvent* Found = Profile->FindEvent(TEXT("Feixue_Attack01"));
	TestNotNull(TEXT("已配置事件应能查到"), Found);
	TestTrue(TEXT("ContainsEvent 应命中已配置事件"), Profile->ContainsEvent(TEXT("Feixue_Attack01")));

	TestFalse(TEXT("未配置事件查找应返回 nullptr"), Profile->FindEvent(TEXT("Feixue_Missing")) != nullptr);
	TestFalse(TEXT("未配置事件 ContainsEvent 应为 false"), Profile->ContainsEvent(TEXT("Feixue_Missing")));
	TestFalse(TEXT("None 事件查找应返回 nullptr"), Profile->FindEvent(NAME_None) != nullptr);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FADCombatAudioImpactStrengthMappingTest,
	"ActionDemo.Audio.CombatAudioComponent.ImpactStrengthMapping",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FADCombatAudioImpactStrengthMappingTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Light 应映射 Hit_Light"),
		UADCombatAudioComponent::ResolveImpactEventId(EADCombatImpactStrength::Light), FName(TEXT("Hit_Light")));
	TestEqual(TEXT("Medium 应映射 Hit_Medium"),
		UADCombatAudioComponent::ResolveImpactEventId(EADCombatImpactStrength::Medium), FName(TEXT("Hit_Medium")));
	TestEqual(TEXT("Heavy 应映射 Hit_Heavy"),
		UADCombatAudioComponent::ResolveImpactEventId(EADCombatImpactStrength::Heavy), FName(TEXT("Hit_Heavy")));
	TestEqual(TEXT("Burst 应映射 Hit_Burst"),
		UADCombatAudioComponent::ResolveImpactEventId(EADCombatImpactStrength::Burst), FName(TEXT("Hit_Burst")));
	TestEqual(TEXT("None 应映射 None"),
		UADCombatAudioComponent::ResolveImpactEventId(EADCombatImpactStrength::None), NAME_None);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FADCombatAudioVolumePitchResolveTest,
	"ActionDemo.Audio.CombatAudioComponent.VolumePitchResolve",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FADCombatAudioVolumePitchResolveTest::RunTest(const FString& Parameters)
{
	FADCombatAudioEvent Event;
	Event.VolumeScale = 0.8f;
	Event.VolumeRandomDeviation = 0.0f;
	Event.PitchScale = 1.2f;
	Event.PitchRandomDeviation = 0.0f;

	float Volume = 0.0f;
	float Pitch = 0.0f;
	UADCombatAudioComponent::ResolveVolumeAndPitch(Event, Volume, Pitch);
	TestEqual(TEXT("零随机幅度应返回中心音量"), Volume, 0.8f);
	TestEqual(TEXT("零随机幅度应返回中心音调"), Pitch, 1.2f);

	// 满幅度音量：多次采样都应落在 [0, 2*Scale]。
	Event.VolumeRandomDeviation = 1.0f;
	for (int32 Iteration = 0; Iteration < 100; ++Iteration)
	{
		UADCombatAudioComponent::ResolveVolumeAndPitch(Event, Volume, Pitch);
		if (Volume < 0.0f || Volume > 1.6f + KINDA_SMALL_NUMBER)
		{
			AddError(FString::Printf(TEXT("满幅度音量采样越界: %f"), Volume));
			break;
		}
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FADCombatAudioMissingConfigurationSafeFailureTest,
	"ActionDemo.Audio.CombatAudioProfile.MissingConfigurationSafeFailure",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FADCombatAudioMissingConfigurationSafeFailureTest::RunTest(const FString& Parameters)
{
	// 缺失事件安全失败：空 Profile 查任何事件都返回 nullptr，供调用方跳过。
	UADCombatAudioProfile* EmptyProfile = NewObject<UADCombatAudioProfile>();
	TestFalse(TEXT("空 Profile 不应包含任何事件"), EmptyProfile->ContainsEvent(TEXT("Hit_Light")));
	TestFalse(TEXT("空 Profile 查找应返回 nullptr"), EmptyProfile->FindEvent(TEXT("Hit_Light")) != nullptr);

	// 变体为空的事件：SelectVariantIndex 安全失败。
	FADCombatAudioEvent& NoVariants = EmptyProfile->Events.AddDefaulted_GetRef();
	NoVariants.EventId = TEXT("Hit_Light");
	int32 OutIndex = INDEX_NONE;
	TestFalse(TEXT("空变体列表应选择失败"), UADCombatAudioProfile::SelectVariantIndex(NoVariants.Variants.Num(), INDEX_NONE, OutIndex));

	UADCombatAudioComponent* UnownedAudio = NewObject<UADCombatAudioComponent>();
	UnownedAudio->PlayDefenseSuccess(EmptyProfile, NoVariants.EventId);
	TestEqual(TEXT("无 Owner 不应提交播放"), UnownedAudio->DebugLastVariantIndex, INDEX_NONE);
	return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FADCombatAudioCoverageTest,
	"ActionDemo.Audio.CombatAudioCoverage",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

// 端到端覆盖回归：爆发/技能/形态切换动作的瞬态音事件、死亡目标不产生命中音，
// 以及 Profile 内命中/攻击事件的播放模式与衰减、并发配置。
bool FADCombatAudioCoverageTest::RunTest(const FString& Parameters)
{
	struct FAbilityEventExpectation
	{
		const TCHAR* AbilityPath;
		const TCHAR* MontageName;
		TArray<FName> ExpectedEvents;
	};

	const TArray<FAbilityEventExpectation> Expectations = {
		{TEXT("/Game/ActionDemo/Characters/Feixue/GAS/GA_Feixue_BurstAttack_1.GA_Feixue_BurstAttack_1_C"),
			TEXT("AM_Feixue_AttackBurst01"), {TEXT("FeixueBurst_Attack1")}},
		{TEXT("/Game/ActionDemo/Characters/Feixue/GAS/GA_Feixue_CommonSkill.GA_Feixue_CommonSkill_C"),
			TEXT("AM_Feixue_CommonSkill"), {TEXT("Feixue_Skill")}},
		{TEXT("/Game/ActionDemo/Characters/Feixue/GAS/GA_Feixue_SwitchAttack_Common.GA_Feixue_SwitchAttack_Common_C"),
			TEXT("AM_Feixue_Burst01"), {TEXT("Feixue_Standchange"), TEXT("Feixue_Burst1")}},
	};

	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("应能创建覆盖测试 World"), TestWorld))
	{
		return false;
	}
	FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
	WorldContext.SetCurrentWorld(TestWorld);
	ON_SCOPE_EXIT
	{
		GEngine->DestroyWorldContext(TestWorld);
		TestWorld->DestroyWorld(false);
	};

	AADCharacterBase* Character = TestWorld->SpawnActor<AADCharacterBase>();
	AADCharacterBase* Target = TestWorld->SpawnActor<AADCharacterBase>();
	if (!TestNotNull(TEXT("应能生成角色"), Character) || !TestNotNull(TEXT("应能生成目标"), Target))
	{
		return false;
	}
	Character->DispatchBeginPlay();
	Target->DispatchBeginPlay();

	USkeletalMeshComponent* Mesh = Character->GetMesh();
	USkeletalMesh* SkelMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/ActionDemo/Characters/Feixue/Meshes/SK_Feixue.SK_Feixue"));
	if (!TestNotNull(TEXT("应能加载飞雪骨骼网格"), SkelMesh) || Mesh == nullptr)
	{
		return false;
	}
	Mesh->SetSkeletalMesh(SkelMesh);
	Mesh->SetAnimInstanceClass(UAnimInstance::StaticClass());
	Mesh->InitAnim(true);

	UADCombatComponent* CombatComponent = Character->GetCombatComponent();
	UADCombatAudioComponent* AudioComponent = Character->GetCombatAudioComponent();
	UAnimInstance* AnimInstance = Mesh->GetAnimInstance();
	if (!TestNotNull(TEXT("战斗组件应存在"), CombatComponent)
		|| !TestNotNull(TEXT("音频组件应存在"), AudioComponent)
		|| !TestNotNull(TEXT("AnimInstance 应存在"), AnimInstance))
	{
		return false;
	}

	const UADCombatAudioProfile* Profile = nullptr;
	for (const FAbilityEventExpectation& Expectation : Expectations)
	{
		UClass* AbilityClass = StaticLoadClass(UADGameplayAbility_AttackBase::StaticClass(), nullptr, Expectation.AbilityPath);
		if (!TestNotNull(FString::Printf(TEXT("应能加载 %s"), Expectation.MontageName), AbilityClass))
		{
			continue;
		}
		const UADGameplayAbility_AttackBase* CDO = Cast<UADGameplayAbility_AttackBase>(AbilityClass->GetDefaultObject());
		if (CDO == nullptr || CDO->ActionData == nullptr || CDO->ActionData->AttackMontage == nullptr)
		{
			AddError(FString::Printf(TEXT("%s 缺少 ActionData/Montage"), Expectation.MontageName));
			continue;
		}
		UAnimMontage* Montage = CDO->ActionData->AttackMontage;
		if (!TestTrue(FString::Printf(TEXT("%s 应为飞雪 Montage"), Expectation.MontageName),
			Montage->GetName().Equals(Expectation.MontageName)))
		{
			continue;
		}
		Profile = CDO->ActionData->CombatAudioProfile.Get();
		if (!TestNotNull(TEXT("ActionData 应接线音频 Profile"), Profile))
		{
			continue;
		}

		// 登记真实动作上下文后，Montage 播放中调用通知；形态切换应触发起手音与挥击音。
		const int32 Serial = CombatComponent->NotifyActionStartedWithContext(CDO->AbilityTag, AbilityClass, Target);
		AnimInstance->Montage_Play(Montage, 1.0f);
		const auto* Instance = AnimInstance->GetActiveInstanceForMontage(Montage);
		if (!TestNotNull(TEXT("音效测试需启动对应的 Montage 实例"), Instance)) continue;
		CombatComponent->RegisterActionMontageInstance(Serial, Instance->GetInstanceID());
		FAnimNotifyEventReference Reference;
		Reference.AddContextData<UE::Anim::FAnimNotifyMontageInstanceContext>(Instance->GetInstanceID());

		TArray<FName> FiredEvents;
		for (const FAnimNotifyEvent& NotifyEvent : Montage->Notifies)
		{
			if (UADAnimNotify_CombatAudio* AudioNotify = Cast<UADAnimNotify_CombatAudio>(NotifyEvent.Notify))
			{
				const int32 Before = AudioComponent->DebugNotifyEventCount;
				AudioNotify->Notify(Character->GetMesh(), Montage, Reference);
				if (AudioComponent->DebugNotifyEventCount > Before)
				{
					FiredEvents.Add(AudioComponent->DebugLastNotifyEventId);
				}
			}
		}
		for (const FName& Expected : Expectation.ExpectedEvents)
		{
			TestTrue(FString::Printf(TEXT("%s 应触发事件 %s"), Expectation.MontageName, *Expected.ToString()),
				FiredEvents.Contains(Expected));
		}
	}

	if (Profile != nullptr)
	{
		// 命中事件必须是带衰减与并发的 3D 播放；攻击事件默认 2D。
		const FADCombatAudioEvent* HitLight = Profile->FindEvent(TEXT("Hit_Light"));
		if (TestNotNull(TEXT("Hit_Light 事件应存在"), HitLight))
		{
			TestEqual(TEXT("命中事件应为 AtLocation 播放"), HitLight->PlayMode, EADCombatAudioPlayMode::AtLocation);
			TestTrue(TEXT("命中事件应配置衰减"), HitLight->Attenuation != nullptr);
			TestTrue(TEXT("命中事件应配置并发"), HitLight->Concurrency != nullptr);
		}
		const FADCombatAudioEvent* Attack1 = Profile->FindEvent(TEXT("Feixue_Attack1"));
		if (TestNotNull(TEXT("Feixue_Attack1 事件应存在"), Attack1))
		{
			TestEqual(TEXT("攻击事件应为 2D 播放"), Attack1->PlayMode, EADCombatAudioPlayMode::Sound2D);
		}
	}

	// 死亡目标：命中确认在目标死亡时早退，命中音不播放。
	const int32 BeforeDeath = AudioComponent->DebugHitImpactCount;
	Target->HandleDeath();
	TestTrue(TEXT("目标应进入死亡状态"), Target->IsDead());

	UClass* Attack1Class = StaticLoadClass(UADGameplayAbility_AttackBase::StaticClass(), nullptr,
		TEXT("/Game/ActionDemo/Characters/Feixue/GAS/GA_Feixue_CommonAttack_1.GA_Feixue_CommonAttack_1_C"));
	const UADGameplayAbility_AttackBase* Attack1CDO = Cast<UADGameplayAbility_AttackBase>(Attack1Class->GetDefaultObject());
	FADCombatHitEventData DeadHit;
	DeadHit.InstigatorCharacter = Character;
	DeadHit.TargetCharacter = Target;
	DeadHit.SourceActionTag = Attack1CDO->AbilityTag;
	DeadHit.SourceActionSerial = CombatComponent->NotifyActionStartedWithContext(
		Attack1CDO->AbilityTag, Attack1Class, nullptr);
	DeadHit.CombatAudioProfile = Attack1CDO->ActionData->CombatAudioProfile;
	DeadHit.ImpactStrength = EADCombatImpactStrength::Medium;
	CombatComponent->HandleHitConfirmed(DeadHit);
	TestEqual(TEXT("目标死亡时不应产生命中音"), AudioComponent->DebugHitImpactCount, BeforeDeath);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FADCombatAudioChainTest,
	"ActionDemo.Audio.CombatAudioChain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

// 端到端链路回归（瞬态世界，不依赖渲染设备）：
// 真实 Montage 播放驱动 AD Combat Audio 通知 -> 组件按当前动作 Profile 解析事件并播放；
// 真实命中事件驱动命中音与强度映射；挥空与极限闪避不产生命中音；旧动作迟到通知被拒绝。
bool FADCombatAudioChainTest::RunTest(const FString& Parameters)
{
	UClass* Attack1Class = StaticLoadClass(UADGameplayAbility_AttackBase::StaticClass(), nullptr,
		TEXT("/Game/ActionDemo/Characters/Feixue/GAS/GA_Feixue_CommonAttack_1.GA_Feixue_CommonAttack_1_C"));
	if (!TestNotNull(TEXT("应能加载飞雪普通攻击一 Ability 类"), Attack1Class))
	{
		return false;
	}
	const UADGameplayAbility_AttackBase* Attack1CDO = Cast<UADGameplayAbility_AttackBase>(Attack1Class->GetDefaultObject());
	if (!TestNotNull(TEXT("普通攻击一应有 CDO"), Attack1CDO) || Attack1CDO->ActionData == nullptr)
	{
		AddError(TEXT("普通攻击一 CDO 缺少 ActionData"));
		return false;
	}
	UAnimMontage* Montage1 = Attack1CDO->ActionData->AttackMontage;
	const UADCombatAudioProfile* Profile = Attack1CDO->ActionData->CombatAudioProfile;
	if (!TestNotNull(TEXT("普通攻击一 Montage 应已配置"), Montage1)
		|| !TestNotNull(TEXT("普通攻击一 ActionData 应接线音频 Profile"), Profile))
	{
		return false;
	}

	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("应能创建音频链路测试 World"), TestWorld))
	{
		return false;
	}
	// 手动世界 Tick 需要有效的 WorldContext；瞬态测试世界不在引擎世界列表中。
	FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
	WorldContext.SetCurrentWorld(TestWorld);
	ON_SCOPE_EXIT
	{
		GEngine->DestroyWorldContext(TestWorld);
		TestWorld->DestroyWorld(false);
	};

	AADCharacterBase* Character = TestWorld->SpawnActor<AADCharacterBase>();
	AADCharacterBase* Target = TestWorld->SpawnActor<AADCharacterBase>();
	if (!TestNotNull(TEXT("应能生成攻击者角色"), Character) || !TestNotNull(TEXT("应能生成目标角色"), Target))
	{
		return false;
	}

	// 瞬态世界不会自动派发 BeginPlay；显式派发以完成组件绑定与动画初始化。
	Character->DispatchBeginPlay();
	Target->DispatchBeginPlay();

	USkeletalMeshComponent* Mesh = Character->GetMesh();
	USkeletalMesh* SkelMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/ActionDemo/Characters/Feixue/Meshes/SK_Feixue.SK_Feixue"));
	if (!TestNotNull(TEXT("应能加载飞雪骨骼网格"), SkelMesh) || Mesh == nullptr)
	{
		return false;
	}
	Mesh->SetSkeletalMesh(SkelMesh);
	Mesh->SetAnimInstanceClass(UAnimInstance::StaticClass());
	Mesh->InitAnim(true);

	UADCombatComponent* CombatComponent = Character->GetCombatComponent();
	UADCombatAudioComponent* AudioComponent = Character->GetCombatAudioComponent();
	if (!TestNotNull(TEXT("角色应有战斗组件"), CombatComponent) || !TestNotNull(TEXT("角色应有音频组件"), AudioComponent))
	{
		return false;
	}

	// 挥空基线：任何瞬态音播放前不应有命中音。
	TestEqual(TEXT("命中音计数初始应为 0"), AudioComponent->DebugHitImpactCount, 0);

	// 注册当前动作上下文（等同攻击 Ability Commit 后登记的战斗事实）。
	const int32 Serial = CombatComponent->NotifyActionStartedWithContext(
		Attack1CDO->AbilityTag, Attack1Class, Cast<AADCharacterBase>(Target));
	TestTrue(TEXT("应能登记当前动作上下文"), Serial != INDEX_NONE);

	UAnimInstance* AnimInstance = Mesh->GetAnimInstance();
	if (!TestNotNull(TEXT("网格应能创建 AnimInstance"), AnimInstance))
	{
		return false;
	}

	// Montage 通知放置校验：资产内应存在 Feixue_Attack1 音频通知。
	UADAnimNotify_CombatAudio* PlacedNotify = nullptr;
	for (const FAnimNotifyEvent& NotifyEvent : Montage1->Notifies)
	{
		if (UADAnimNotify_CombatAudio* AudioNotify = Cast<UADAnimNotify_CombatAudio>(NotifyEvent.Notify))
		{
			PlacedNotify = AudioNotify;
		}
	}
	if (!TestNotNull(TEXT("Montage 内应放置 AD Combat Audio 通知"), PlacedNotify))
	{
		return false;
	}
	TestEqual(TEXT("Montage 通知事件应为 Feixue_Attack1"), PlacedNotify->EventId, FName(TEXT("Feixue_Attack1")));

	// 以 Montage 播放中状态调用通知（与引擎 Montage 时机分发的同一路径），
	// 验证当前动作/来源动画/Montage 活跃校验、Profile 解析与变体选择。
	AnimInstance->Montage_Play(Montage1, 1.0f);
	const auto* Instance = AnimInstance->GetActiveInstanceForMontage(Montage1);
	if (!TestNotNull(TEXT("普攻播放实例"), Instance)) return false;
	PlacedNotify->Notify(Mesh, Montage1, FAnimNotifyEventReference());
	TestEqual(TEXT("无播放实例信息不得伪造音效触发"), AudioComponent->DebugNotifyEventCount, 0);
	FAnimNotifyEventReference Reference;
	Reference.AddContextData<UE::Anim::FAnimNotifyMontageInstanceContext>(Instance->GetInstanceID());
	PlacedNotify->Notify(Mesh, Montage1, Reference);
	TestEqual(TEXT("未登记的同资产播放不得借用攻击音效"), AudioComponent->DebugNotifyEventCount, 0);
	TestEqual(TEXT("被拒绝的请求不应把首个变体记为已播放"),
		AudioComponent->GetLastSelectedVariantIndex(Profile, PlacedNotify->EventId), INDEX_NONE);
	CombatComponent->RegisterActionMontageInstance(Serial, Instance->GetInstanceID());
	PlacedNotify->Notify(Mesh, Montage1, Reference);
	TestTrue(TEXT("Montage 通知应触发瞬态音播放"), AudioComponent->DebugNotifyEventCount > 0);
	if (AudioComponent->DebugNotifyEventCount > 0)
	{
		TestEqual(TEXT("瞬态音应解析为 Feixue_Attack1"),
			AudioComponent->DebugLastNotifyEventId, FName(TEXT("Feixue_Attack1")));
		TestTrue(TEXT("瞬态音应选中有效变体"), AudioComponent->DebugLastVariantIndex >= 0);
	}

	// 多变体不连续重复：同一事件连续播放两次应选中不同变体。
	AudioComponent->PlayNotifyEvent(TEXT("Feixue_Attack1"), Montage1);
	const int32 FirstIndex = AudioComponent->DebugLastVariantIndex;
	AudioComponent->PlayNotifyEvent(TEXT("Feixue_Attack1"), Montage1);
	const int32 SecondIndex = AudioComponent->DebugLastVariantIndex;
	const FADCombatAudioEvent* AttackEvent = Profile->FindEvent(TEXT("Feixue_Attack1"));
	if (AttackEvent != nullptr && AttackEvent->Variants.Num() > 1)
	{
		TestNotEqual(TEXT("同一事件连续两次不应选中同一变体"), FirstIndex, SecondIndex);
	}

	TestEqual(TEXT("同事件保留上次提交的变体"),
		AudioComponent->GetLastSelectedVariantIndex(Profile, PlacedNotify->EventId), SecondIndex);
	TestEqual(TEXT("其他事件首播没有历史"),
		AudioComponent->GetLastSelectedVariantIndex(Profile, TEXT("Hit_Light")), INDEX_NONE);

	// 挥空：Montage 播放后仍未发送任何命中事件，命中音计数必须保持 0。
	TestEqual(TEXT("挥空不应产生命中音"), AudioComponent->DebugHitImpactCount, 0);

	// 旧动作迟到通知拒绝：切换当前动作到普通攻击二后，普通攻击一 Montage 的通知必须被拒绝。
	UClass* Attack2Class = StaticLoadClass(UADGameplayAbility_AttackBase::StaticClass(), nullptr,
		TEXT("/Game/ActionDemo/Characters/Feixue/GAS/GA_Feixue_CommonAttack_2.GA_Feixue_CommonAttack_2_C"));
	if (TestNotNull(TEXT("应能加载飞雪普通攻击二 Ability 类"), Attack2Class))
	{
		const int32 BeforeReject = AudioComponent->DebugNotifyEventCount;
		CombatComponent->NotifyActionStartedWithContext(
			Cast<UADGameplayAbility_AttackBase>(Attack2Class->GetDefaultObject())->AbilityTag, Attack2Class, nullptr);
		UADAnimNotify_CombatAudio* Probe = NewObject<UADAnimNotify_CombatAudio>();
		Probe->EventId = TEXT("Feixue_Attack1");
		Probe->Notify(Mesh, Montage1, Reference);
		TestEqual(TEXT("旧动作 Montage 的迟到通知应被拒绝"), AudioComponent->DebugNotifyEventCount, BeforeReject);
	}

	// 预测防御：已抵消窗口不广播普通命中音。
	const int32 DefenseSerial = CombatComponent->GetCombatSnapshot().CurrentActionSerial;
	const auto DefenseWindow = Character->GetAttackPredictionComponent()->BeginWindow(NewObject<UADAnimNotifyState_HitDetection>(), DefenseSerial);
	FADDefenseResult Defense;
	Defense.bSucceeded = true;
	FADPredictedHit Incoming;
	Incoming.Source = Character;
	Incoming.Window = DefenseWindow;
	Defense.Hits.Add(Incoming);
	Target->GetDefenseComponent()->CommitDefenseResult(Defense);
	FADCombatHitEventData PerfectHit;
	PerfectHit.InstigatorCharacter = Character;
	PerfectHit.TargetCharacter = Target;
	PerfectHit.SourceActionTag = Attack1CDO->AbilityTag;
	PerfectHit.SourceActionSerial = DefenseSerial;
	PerfectHit.WindowIdentity = DefenseWindow;
	PerfectHit.CombatAudioProfile = const_cast<UADCombatAudioProfile*>(Profile);
	PerfectHit.ImpactStrength = EADCombatImpactStrength::Light;
	PerfectHit.HitLocation = FVector(100.0f, 0.0f, 0.0f);
	const int32 BeforePerfect = AudioComponent->DebugHitImpactCount;
	CombatComponent->HandleHitConfirmed(PerfectHit);
	TestEqual(TEXT("极限闪避不应产生普通命中音"), AudioComponent->DebugHitImpactCount, BeforePerfect);
	Target->GetDefenseComponent()->ResetDefense();

	// 普通有效命中：广播后命中音按冻结强度在命中位置播放。
	const int32 BeforeHit = AudioComponent->DebugHitImpactCount;
	CombatComponent->HandleHitConfirmed(PerfectHit);
	TestEqual(TEXT("普通命中应产生一次命中音"), AudioComponent->DebugHitImpactCount, BeforeHit + 1);
	TestEqual(TEXT("命中音应映射 Hit_Light"), AudioComponent->DebugLastImpactEventId, FName(TEXT("Hit_Light")));
	TestEqual(TEXT("命中强度应保持 Light"), AudioComponent->DebugLastImpactStrength, EADCombatImpactStrength::Light);

	UADCombatAudioProfile* TestProfile = NewObject<UADCombatAudioProfile>();
	FADCombatAudioEvent& Attached = TestProfile->Events.AddDefaulted_GetRef();
	Attached.EventId = TEXT("Hit_Light");
	Attached.PlayMode = EADCombatAudioPlayMode::Attached;
	PerfectHit.CombatAudioProfile = TestProfile;
	const int32 Submitted = AudioComponent->DebugHitImpactCount;
	AudioComponent->PlayHitImpact(PerfectHit);
	Attached.Variants.Add(nullptr);
	AudioComponent->PlayHitImpact(PerfectHit);
	TestEqual(TEXT("缺失变体不记作已提交"), AudioComponent->DebugHitImpactCount, Submitted);
	TestEqual(TEXT("同名事件在其他 Profile 内仍为首次播放"),
		AudioComponent->GetLastSelectedVariantIndex(TestProfile, Attached.EventId), INDEX_NONE);

	const FADCombatAudioEvent* HitLight = Profile->FindEvent(Attached.EventId);
	if (!TestTrue(TEXT("应有可用的命中音"), HitLight && !HitLight->Variants.IsEmpty() && HitLight->Variants[0]))
	{
		return false;
	}
	Attached.Variants[0] = HitLight->Variants[0];
	Attached.Attenuation = HitLight->Attenuation;
	Attached.AttachSocketName = TEXT("MissingAudioSocket");
	AudioComponent->PlayHitImpact(PerfectHit);
	TestEqual(TEXT("无效插槽不应退回根位置播放"), AudioComponent->DebugHitImpactCount, Submitted);
	Attached.AttachSocketName = Mesh->GetBoneName(0);
	TestFalse(TEXT("角色应有根骨骼"), Attached.AttachSocketName.IsNone());
	AudioComponent->PlayHitImpact(PerfectHit);
	TestEqual(TEXT("有效骨骼可提交挂接音"), AudioComponent->DebugHitImpactCount, Submitted + 1);
	Attached.AttachSocketName = NAME_None;
	AudioComponent->PlayHitImpact(PerfectHit);
	TestEqual(TEXT("未配置插槽时可挂接到根组件"), AudioComponent->DebugHitImpactCount, Submitted + 2);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
