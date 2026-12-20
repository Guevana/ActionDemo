#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Components/Combat/ADDefenseComponent.h"
#include "Animation/Notifies/ADAnimNotifyState_HitDetection.h"
#include "Misc/AutomationTest.h"
#include "AbilitySystem/ADAbilitySystemComponent.h"
#include "Animation/Notifies/ADAnimNotify_CombatVFX.h"
#include "Animation/Notifies/ADAnimNotifyState_CombatVFX.h"
#include "Components/VFX/ADCombatVFXProfile.h"
#include "Misc/DataValidation.h"
#include "Misc/ScopeExit.h"
#include "NiagaraSystem.h"
#include "Character/Base/ADCharacterBase.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/VFX/ADCombatVFXComponent.h"
#include "Core/Tags/ADGameplayTags.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADCombatVFXProfileLookupTest, "ActionDemo.VFX.Profile.EventLookup", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FADCombatVFXProfileLookupTest::RunTest(const FString& Parameters)
{
	UADCombatVFXProfile* Profile=NewObject<UADCombatVFXProfile>();
	FADCombatVFXEvent& Event=Profile->Events.AddDefaulted_GetRef(); Event.EventId=TEXT("CommonAttack1.Slash");
	TestNotNull(TEXT("已配置事件应可查找"),Profile->FindEvent(Event.EventId));
	TestTrue(TEXT("ContainsEvent 应识别已配置事件"),Profile->ContainsEvent(Event.EventId));
	TestNull(TEXT("未知事件应安全返回空"),Profile->FindEvent(TEXT("Missing")));
	TestFalse(TEXT("ContainsEvent 应拒绝未知事件"),Profile->ContainsEvent(TEXT("Missing")));
#if WITH_EDITOR
	TestTrue(TEXT("瞬态 VFX Notify 必须在动画编辑器触发"), NewObject<UADAnimNotify_CombatVFX>()->ShouldFireInEditor());
	TestTrue(TEXT("窗口 VFX Notify 必须在动画编辑器触发"), NewObject<UADAnimNotifyState_CombatVFX>()->ShouldFireInEditor());
#endif
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADCombatVFXProfileValidationTest, "ActionDemo.VFX.Profile.Validation", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FADCombatVFXProfileValidationTest::RunTest(const FString& Parameters)
{
	UADCombatVFXProfile* Profile=NewObject<UADCombatVFXProfile>();
	FADCombatVFXEvent& Event=Profile->Events.AddDefaulted_GetRef();
	Event.EventId=TEXT("Valid.Window"); Event.EventKind=EADCombatVFXEventKind::Window; Event.NiagaraSystem=NewObject<UNiagaraSystem>(); Event.SpawnMode=EADCombatVFXSpawnMode::Attached; Event.AttachSocketName=TEXT("Weapon_r");
	FDataValidationContext ValidContext;
	TestEqual(TEXT("合法事件应通过验证"),Profile->IsDataValid(ValidContext),EDataValidationResult::Valid);

	Event.SpawnMode = EADCombatVFXSpawnMode::AtCharacterFeet;
	FDataValidationContext FeetSocketContext;
	TestEqual(TEXT("脚下快照不能保留无效的 Socket"), Profile->IsDataValid(FeetSocketContext), EDataValidationResult::Invalid);
	Event.AttachSocketName = NAME_None;
	FDataValidationContext FeetContext;
	TestEqual(TEXT("脚下快照不依赖 Socket"), Profile->IsDataValid(FeetContext), EDataValidationResult::Valid);

	FADCombatVFXEvent Duplicate=Event; Profile->Events.Add(Duplicate);
	FDataValidationContext DuplicateContext;
	TestEqual(TEXT("重复 EventId 应验证失败"),Profile->IsDataValid(DuplicateContext),EDataValidationResult::Invalid);
	Profile->Events.SetNum(1);

	Profile->Events[0].NiagaraSystem=nullptr;
	FDataValidationContext EmptySystemContext;
	TestEqual(TEXT("空 Niagara 应验证失败"),Profile->IsDataValid(EmptySystemContext),EDataValidationResult::Invalid);
	Profile->Events[0].NiagaraSystem=NewObject<UNiagaraSystem>();
	Profile->Events[0].EventKind=EADCombatVFXEventKind::Hit; Profile->Events[0].SpawnMode=EADCombatVFXSpawnMode::Attached;
	FDataValidationContext InvalidCombinationContext;
	TestEqual(TEXT("Hit 非命中位置模式应验证失败"),Profile->IsDataValid(InvalidCombinationContext),EDataValidationResult::Invalid);
	Profile->Events[0].SpawnMode=EADCombatVFXSpawnMode::AtHitLocation; Profile->Events[0].AttachSocketName=TEXT("InvalidSocket");
	FDataValidationContext InvalidHitSocketContext;
	TestEqual(TEXT("命中位置模式配置 Socket 应验证失败"),Profile->IsDataValid(InvalidHitSocketContext),EDataValidationResult::Invalid);

	Profile->Events[0].EventKind=EADCombatVFXEventKind::Burst; Profile->Events[0].SpawnMode=EADCombatVFXSpawnMode::AtSocketSnapshot; Profile->Events[0].AttachSocketName=NAME_None;
	FDataValidationContext MissingSnapshotSocketContext;
	TestEqual(TEXT("Socket 快照模式缺少 Socket 时应验证失败"),Profile->IsDataValid(MissingSnapshotSocketContext),EDataValidationResult::Invalid);
	Profile->Events[0].AttachSocketName=TEXT("WeaponTip");
	FADCombatVFXUserParameter& Parameter=Profile->Events[0].UserParameters.AddDefaulted_GetRef(); Parameter.ParameterName=TEXT("User.Tint"); Parameter.Type=EADCombatVFXUserParameterType::LinearColor;
	FDataValidationContext ValidParameterContext;
	TestEqual(TEXT("合法 Niagara 用户参数应通过验证"),Profile->IsDataValid(ValidParameterContext),EDataValidationResult::Valid);
	const FADCombatVFXUserParameter DuplicateParameter=Parameter; Profile->Events[0].UserParameters.Add(DuplicateParameter);
	FDataValidationContext DuplicateParameterContext;
	TestEqual(TEXT("重复 Niagara 用户参数应验证失败"),Profile->IsDataValid(DuplicateParameterContext),EDataValidationResult::Invalid);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADCombatVFXAttachComponentResolutionTest, "ActionDemo.VFX.Attachment.ComponentResolution", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FADCombatVFXAttachComponentResolutionTest::RunTest(const FString& Parameters)
{
	UWorld* TestWorld=UWorld::CreateWorld(EWorldType::Game,false);
	if(!TestNotNull(TEXT("应能创建 VFX 挂载测试 World"),TestWorld)) return false;
	FWorldContext& WorldContext=GEngine->CreateNewWorldContext(EWorldType::Game); WorldContext.SetCurrentWorld(TestWorld);
	ON_SCOPE_EXIT { GEngine->DestroyWorldContext(TestWorld); TestWorld->DestroyWorld(false); };

	AADCharacterBase* Character=TestWorld->SpawnActor<AADCharacterBase>();
	if(!TestNotNull(TEXT("应能生成测试角色"),Character)) return false;
	Character->DispatchBeginPlay();

	Character->SetActorTransform(FTransform(FRotator(0, 90, 0), FVector(40, 35, 182), FVector(1.5)));
	FADCombatVFXEvent Ground;
	Ground.RelativeLocation = FVector(8, 0, 2);
	Ground.SpawnMode = EADCombatVFXSpawnMode::AtCharacterLocation;
	const FTransform Center = UADCombatVFXComponent::BuildCharacterTransform(Ground, *Character);
	TestTrue(TEXT("中心快照保留角色旋转和缩放"), Center.GetLocation().Equals(FVector(40, 47, 185)));
	Ground.SpawnMode = EADCombatVFXSpawnMode::AtCharacterFeet;
	const FVector Feet = Center.GetLocation() - FVector::UpVector * Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	TestTrue(TEXT("贴花在缩放后胶囊底部应用一次相对变换"), UADCombatVFXComponent::BuildCharacterTransform(Ground, *Character).GetLocation().Equals(Feet));
	AActor* Floor = TestWorld->SpawnActor<AActor>();
	auto* Box = NewObject<UBoxComponent>(Floor);
	Floor->SetRootComponent(Box);
	Box->SetBoxExtent(FVector(200, 200, 5));
	Box->SetCollisionResponseToAllChannels(ECR_Block);
	Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Box->RegisterComponent();
	// 脚下 20 cm，已超出深度 24 cm 的贴花半径，仍在可走台阶范围内。
	const FVector Step = Feet - FVector(0, 0, 20);
	// 相对高度 2 cm 经缩放为 3 cm，另减去台阶盒的半高 5 cm。
	Floor->SetActorLocation(Step - FVector(0, 0, 8));
	TestTrue(TEXT("可行走台阶处贴地并保留相对偏移"), UADCombatVFXComponent::BuildCharacterTransform(Ground, *Character).GetLocation().Equals(Step, .1));
	Floor->Destroy();
	Character->SetActorTransform(FTransform::Identity);

	const auto AddSocketMesh=[Character](FName ComponentName,FName SocketName,FName ComponentTag)
	{
		UStaticMeshComponent* Component=NewObject<UStaticMeshComponent>(Character,ComponentName);
		Character->AddInstanceComponent(Component);
		Component->SetupAttachment(Character->GetMesh());
		if(!ComponentTag.IsNone()) Component->ComponentTags.Add(ComponentTag);
		UStaticMesh* StaticMesh=NewObject<UStaticMesh>(Component);
		UStaticMeshSocket* Socket=NewObject<UStaticMeshSocket>(StaticMesh); Socket->SocketName=SocketName; StaticMesh->Sockets.Add(Socket);
		Component->SetStaticMesh(StaticMesh);
		Component->RegisterComponent();
		return Component;
	};

	UStaticMeshComponent* RightWeapon=AddSocketMesh(TEXT("RightWeapon"),TEXT("WeaponTip"),TEXT("VFX.RightWeapon"));
	RightWeapon->SetWorldScale3D(FVector(0.01));
	UADCombatVFXComponent* VFX=Character->GetCombatVFXComponent();
	FADCombatVFXEvent Event; Event.EventId=TEXT("Test.Trail"); Event.SpawnMode=EADCombatVFXSpawnMode::Attached; Event.AttachSocketName=TEXT("WeaponTip");
	TestEqual(TEXT("主 Mesh 没有 Socket 时应解析其挂载的唯一子网格体"),VFX->ResolveAttachComponent(Event),static_cast<UMeshComponent*>(RightWeapon));
	Event.SpawnMode=EADCombatVFXSpawnMode::AtSocketSnapshot;
	Event.RelativeLocation=FVector(12.0,3.0,-4.0); Event.RelativeRotation=FRotator(25.0,35.0,45.0); Event.RelativeScale=FVector(1.5);
	FTransform SnapshotTransform;
	TestTrue(TEXT("Socket 快照模式应解析触发帧世界变换"),VFX->ResolveSocketSnapshotTransform(Event,SnapshotTransform));
	const FTransform SocketWorld=RightWeapon->GetSocketTransform(Event.AttachSocketName,RTS_World);
	const FTransform ExpectedSnapshot=Event.MakeRelativeTransform()*FTransform(SocketWorld.GetRotation(),SocketWorld.GetLocation(),FVector::OneVector);
	TestTrue(TEXT("Socket 快照应包含 Profile 相对变换"),SnapshotTransform.Equals(ExpectedSnapshot));
	TestTrue(TEXT("Socket 快照不应继承武器组件缩放"),SnapshotTransform.GetScale3D().Equals(Event.RelativeScale));
	TestTrue(TEXT("分离旋转字段应保留 Profile 中输入的欧拉角"),Event.RelativeRotation.Equals(FRotator(25.0,35.0,45.0)));
	Event.SpawnMode=EADCombatVFXSpawnMode::Attached; Event.RelativeLocation=FVector::ZeroVector; Event.RelativeRotation=FRotator::ZeroRotator; Event.RelativeScale=FVector::OneVector;

	UStaticMeshComponent* LeftWeapon=AddSocketMesh(TEXT("LeftWeapon"),TEXT("WeaponTip"),TEXT("VFX.LeftWeapon"));
	AddExpectedMessagePlain(TEXT("VFX Socket 匹配到多个子网格体"), ELogVerbosity::Warning);
	TestNull(TEXT("多个子网格体存在同名 Socket 且未定向时应拒绝"),VFX->ResolveAttachComponent(Event));
	Event.AttachComponentTag=TEXT("VFX.LeftWeapon");
	TestEqual(TEXT("组件 Tag 应消除同名 Socket 歧义"),VFX->ResolveAttachComponent(Event),static_cast<UMeshComponent*>(LeftWeapon));
	Event.AttachComponentTag=TEXT("VFX.Missing");
	AddExpectedMessagePlain(TEXT("VFX Socket 未在角色主 Mesh 或其挂载网格体中找到"), ELogVerbosity::Warning);
	TestNull(TEXT("组件 Tag 不匹配时应安全返回空"),VFX->ResolveAttachComponent(Event));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADCombatVFXHitTransformTest, "ActionDemo.VFX.Hit.Transform", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FADCombatVFXHitTransformTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Light 应映射 Hit.Light"), UADCombatVFXComponent::ResolveHitEventId(EADCombatImpactStrength::Light), FName(TEXT("Hit.Light")));
	TestEqual(TEXT("Medium 应映射 Hit.Medium"), UADCombatVFXComponent::ResolveHitEventId(EADCombatImpactStrength::Medium), FName(TEXT("Hit.Medium")));
	TestEqual(TEXT("Heavy 应映射 Hit.Heavy"), UADCombatVFXComponent::ResolveHitEventId(EADCombatImpactStrength::Heavy), FName(TEXT("Hit.Heavy")));
	TestEqual(TEXT("Burst 应映射 Hit.Burst"), UADCombatVFXComponent::ResolveHitEventId(EADCombatImpactStrength::Burst), FName(TEXT("Hit.Burst")));
	TestEqual(TEXT("None 不应映射命中特效"), UADCombatVFXComponent::ResolveHitEventId(EADCombatImpactStrength::None), NAME_None);

	FADCombatHitEventData HitData;
	HitData.HitLocation=FVector(100.0,200.0,300.0);
	HitData.HitNormal=FVector::UpVector;
	HitData.HitDirection=FVector(1.0,1.0,1.0).GetSafeNormal();
	const FTransform HitTransform=UADCombatVFXComponent::BuildHitTransform(HitData);
	TestTrue(TEXT("命中 Transform 原点应等于 HitLocation"),HitTransform.GetLocation().Equals(HitData.HitLocation));
	TestTrue(TEXT("命中 Transform 本地 +Z 应对齐表面法线"),HitTransform.GetUnitAxis(EAxis::Z).Equals(FVector::UpVector,UE_KINDA_SMALL_NUMBER));
	const FVector ExpectedSurfaceDirection=FVector::VectorPlaneProject(HitData.HitDirection,HitData.HitNormal).GetSafeNormal();
	TestTrue(TEXT("命中 Transform 本地 +X 应对齐表面投影攻击方向"),HitTransform.GetUnitAxis(EAxis::X).Equals(ExpectedSurfaceDirection,UE_KINDA_SMALL_NUMBER));

	FADCombatVFXEvent Event;
	Event.RelativeLocation=FVector(4.0,-3.0,12.0);
	Event.RelativeRotation=FRotator(10.0,20.0,30.0);
	Event.RelativeScale=FVector(1.5,2.0,0.75);
	const FTransform FinalTransform=Event.MakeRelativeTransform()*HitTransform;
	const FVector ExpectedLocation=HitTransform.TransformPosition(Event.RelativeLocation);
	TestTrue(TEXT("命中特效相对位移应在命中坐标系中叠加"),FinalTransform.GetLocation().Equals(ExpectedLocation));
	TestTrue(TEXT("命中特效应保留 Profile 相对缩放"),FinalTransform.GetScale3D().Equals(Event.RelativeScale));
	TestTrue(TEXT("命中特效应叠加 Profile 相对旋转"),
		FinalTransform.GetRotation().Equals(HitTransform.GetRotation()*Event.RelativeRotation.Quaternion(),UE_KINDA_SMALL_NUMBER));

	HitData.HitNormal=FVector::ZeroVector;
	HitData.HitDirection=FVector::ZeroVector;
	TestTrue(TEXT("法线与方向均无效时应回退世界 +Z"),
		UADCombatVFXComponent::BuildHitTransform(HitData).GetUnitAxis(EAxis::Z).Equals(FVector::UpVector,UE_KINDA_SMALL_NUMBER));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADCombatVFXHitChainTest, "ActionDemo.VFX.Hit.ConfirmedChain", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FADCombatVFXHitChainTest::RunTest(const FString& Parameters)
{
	UWorld* TestWorld=UWorld::CreateWorld(EWorldType::Game,false);
	if(!TestNotNull(TEXT("应能创建命中特效测试 World"),TestWorld)) return false;
	FWorldContext& WorldContext=GEngine->CreateNewWorldContext(EWorldType::Game); WorldContext.SetCurrentWorld(TestWorld);
	ON_SCOPE_EXIT { GEngine->DestroyWorldContext(TestWorld); TestWorld->DestroyWorld(false); };

	AADCharacterBase* Instigator=TestWorld->SpawnActor<AADCharacterBase>();
	AADCharacterBase* Target=TestWorld->SpawnActor<AADCharacterBase>();
	AADCharacterBase* Other=TestWorld->SpawnActor<AADCharacterBase>();
	if(!TestNotNull(TEXT("应能生成攻击者"),Instigator)||!TestNotNull(TEXT("应能生成目标"),Target)||!TestNotNull(TEXT("应能生成其他角色"),Other)) return false;
	Instigator->DispatchBeginPlay(); Target->DispatchBeginPlay(); Other->DispatchBeginPlay();

	UADCombatComponent* Combat=Instigator->GetCombatComponent();
	UADCombatVFXComponent* VFX=Instigator->GetCombatVFXComponent();
	if(!TestNotNull(TEXT("攻击者应有 CombatComponent"),Combat)||!TestNotNull(TEXT("攻击者应有 CombatVFXComponent"),VFX)) return false;
	TestTrue(TEXT("VFX Component BeginPlay 应订阅命中确认"),
		Combat->OnCombatHitConfirmed.IsAlreadyBound(VFX,&UADCombatVFXComponent::HandleCombatHitConfirmed));

	UNiagaraSystem* Niagara=LoadObject<UNiagaraSystem>(nullptr,TEXT("/Game/ActionDemo/Fx/FXv2/Niagara/NS_Feixue_HitSpark.NS_Feixue_HitSpark"));
	if(!TestNotNull(TEXT("测试应能加载现有 HitSpark Niagara"),Niagara)) return false;
	UADCombatVFXProfile* FrozenProfile=NewObject<UADCombatVFXProfile>();
	FADCombatVFXEvent& HitEvent=FrozenProfile->Events.AddDefaulted_GetRef();
	HitEvent.EventId=TEXT("Hit.Light"); HitEvent.EventKind=EADCombatVFXEventKind::Hit;
	HitEvent.SpawnMode=EADCombatVFXSpawnMode::AtHitLocation; HitEvent.NiagaraSystem=Niagara;
	HitEvent.RelativeLocation=FVector(0.0,0.0,5.0);

	FADCombatHitEventData HitData;
	HitData.InstigatorCharacter=Instigator; HitData.TargetCharacter=Target;
	HitData.SourceActionTag=ADGameplayTags::Ability_CommonAttack_1; HitData.SourceActionSerial=1;
	HitData.CombatVFXProfile=FrozenProfile; HitData.ImpactStrength=EADCombatImpactStrength::Light;
	HitData.HitLocation=FVector(100.0,20.0,80.0); HitData.HitNormal=FVector::UpVector; HitData.HitDirection=FVector::ForwardVector;

	const int32 BeforeHit=VFX->DebugHitEventCount;
	Combat->HandleHitConfirmed(HitData);
	TestEqual(TEXT("普通确认命中应生成一次命中特效"),VFX->DebugHitEventCount,BeforeHit+1);
	TestEqual(TEXT("命中特效应解析冻结 Profile 的 Hit.Light"),VFX->DebugLastHitEventId,FName(TEXT("Hit.Light")));
	TestTrue(TEXT("命中特效生成位置应包含沿法线的 Profile 偏移"),VFX->DebugLastHitTransform.GetLocation().Equals(HitData.HitLocation+FVector(0.0,0.0,5.0)));

	// 当前动作切换不影响已经冻结进 HitData 的 Profile。
	Combat->NotifyActionStartedWithContext(ADGameplayTags::Ability_CommonAttack_2,nullptr,nullptr);
	Combat->HandleHitConfirmed(HitData);
	TestEqual(TEXT("动作切换后仍应消费冻结 Profile"),VFX->DebugHitEventCount,BeforeHit+2);

	FADCombatHitEventData InvalidHit=HitData;
	InvalidHit.InstigatorCharacter=Other;
	VFX->PlayHitEvent(InvalidHit);
	InvalidHit=HitData; InvalidHit.CombatVFXProfile=nullptr;
	VFX->PlayHitEvent(InvalidHit);
	InvalidHit=HitData; InvalidHit.ImpactStrength=EADCombatImpactStrength::None;
	VFX->PlayHitEvent(InvalidHit);
	InvalidHit=HitData; InvalidHit.CombatVFXProfile=NewObject<UADCombatVFXProfile>();
	VFX->PlayHitEvent(InvalidHit);
	TestEqual(TEXT("Owner 不匹配、空 Profile、None 强度与缺事件均应安全无操作"),VFX->DebugHitEventCount,BeforeHit+2);

 HitData.SourceActionSerial = Combat->GetCombatSnapshot().CurrentActionSerial;
 HitData.WindowIdentity = Instigator->GetAttackPredictionComponent()->BeginWindow(NewObject<UADAnimNotifyState_HitDetection>(), HitData.SourceActionSerial);
 FADDefenseResult Defense; Defense.bSucceeded = true;
 FADPredictedHit Incoming; Incoming.Source = Instigator; Incoming.Window = HitData.WindowIdentity; Defense.Hits.Add(Incoming);
 Target->GetDefenseComponent()->CommitDefenseResult(Defense);
	Combat->HandleHitConfirmed(HitData);
	TestEqual(TEXT("极限闪避不应生成普通命中特效"),VFX->DebugHitEventCount,BeforeHit+2);
	Target->GetDefenseComponent()->ResetDefense();

	Target->HandleDeath();
	Combat->HandleHitConfirmed(HitData);
	TestEqual(TEXT("死亡目标不应生成命中特效"),VFX->DebugHitEventCount,BeforeHit+2);

	VFX->EndPlay(EEndPlayReason::Destroyed);
	TestFalse(TEXT("VFX Component EndPlay 应解除命中确认订阅"),
		Combat->OnCombatHitConfirmed.IsAlreadyBound(VFX,&UADCombatVFXComponent::HandleCombatHitConfirmed));

	UWorld* ServerWorld=UWorld::CreateWorld(EWorldType::PIE,false);
	if(TestNotNull(TEXT("应能创建专用服务器 VFX 测试 World"),ServerWorld))
	{
		FWorldContext& ServerWorldContext=GEngine->CreateNewWorldContext(EWorldType::PIE); ServerWorldContext.SetCurrentWorld(ServerWorld);
		ServerWorld->SetPlayInEditorInitialNetMode(NM_DedicatedServer);
		AADCharacterBase* ServerInstigator=ServerWorld->SpawnActor<AADCharacterBase>();
		AADCharacterBase* ServerTarget=ServerWorld->SpawnActor<AADCharacterBase>();
		if(TestNotNull(TEXT("专用服务器应能生成攻击者"),ServerInstigator)&&TestNotNull(TEXT("专用服务器应能生成目标"),ServerTarget))
		{
			ServerInstigator->DispatchBeginPlay(); ServerTarget->DispatchBeginPlay();
			FADCombatHitEventData ServerHit=HitData;
			ServerHit.InstigatorCharacter=ServerInstigator; ServerHit.TargetCharacter=ServerTarget;
			UADCombatVFXComponent* ServerVFX=ServerInstigator->GetCombatVFXComponent();
			ServerVFX->PlayHitEvent(ServerHit);
			TestEqual(TEXT("专用服务器不应生成 Niagara"),ServerVFX->DebugHitEventCount,0);
		}
		GEngine->DestroyWorldContext(ServerWorld); ServerWorld->DestroyWorld(false);
	}
	return true;
}
#endif
