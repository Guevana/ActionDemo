#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"
#include "Animation/Notifies/ADAnimNotify_CombatVFX.h"
#include "Animation/Notifies/ADAnimNotifyState_CombatVFX.h"
#include "Components/VFX/ADCombatVFXProfile.h"
#include "Misc/DataValidation.h"
#include "Misc/ScopeExit.h"
#include "NiagaraSystem.h"
#include "Character/Base/ADCharacterBase.h"
#include "Components/StaticMeshComponent.h"
#include "Components/VFX/ADCombatVFXComponent.h"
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

	FADCombatVFXEvent Duplicate=Event; Profile->Events.Add(Duplicate);
	FDataValidationContext DuplicateContext;
	TestEqual(TEXT("重复 EventId 应验证失败"),Profile->IsDataValid(DuplicateContext),EDataValidationResult::Invalid);
	Profile->Events.SetNum(1);

	Profile->Events[0].NiagaraSystem=nullptr;
	FDataValidationContext EmptySystemContext;
	TestEqual(TEXT("空 Niagara 应验证失败"),Profile->IsDataValid(EmptySystemContext),EDataValidationResult::Invalid);
	Profile->Events[0].NiagaraSystem=NewObject<UNiagaraSystem>();
	Profile->Events[0].EventKind=EADCombatVFXEventKind::HitReserved; Profile->Events[0].SpawnMode=EADCombatVFXSpawnMode::Attached;
	FDataValidationContext InvalidCombinationContext;
	TestEqual(TEXT("HitReserved 非命中位置模式应验证失败"),Profile->IsDataValid(InvalidCombinationContext),EDataValidationResult::Invalid);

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
	TestNull(TEXT("多个子网格体存在同名 Socket 且未定向时应拒绝"),VFX->ResolveAttachComponent(Event));
	Event.AttachComponentTag=TEXT("VFX.LeftWeapon");
	TestEqual(TEXT("组件 Tag 应消除同名 Socket 歧义"),VFX->ResolveAttachComponent(Event),static_cast<UMeshComponent*>(LeftWeapon));
	Event.AttachComponentTag=TEXT("VFX.Missing");
	TestNull(TEXT("组件 Tag 不匹配时应安全返回空"),VFX->ResolveAttachComponent(Event));
	return true;
}
#endif
