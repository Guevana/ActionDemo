#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Components/Combat/ADDefenseComponent.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Components/Combat/ADHitGeometry.h"
#include "Components/Input/ADAbilityQueueComponent.h"
#include "Character/Base/ADCharacterBase.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_AttackBase.h"
#include "Animation/Notifies/ADAnimNotifyState_HitDetection.h"
#include "Core/Tags/ADGameplayTags.h"
#include "Engine/World.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/Combat/ADHitDetectionComponent.h"
#include "Character/Enemy/ADEnemyCharacter.h"
#include "AbilitySystem/Data/ADCombatActionData.h"
#include "Input/Data/ADInputConfigData.h"
#include "InputAction.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADDefenseWindowIdentityTest, "ActionDemo.Defense.WindowIsolation", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FADDefenseWindowIdentityTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	auto* Source = World->SpawnActor<AADCharacterBase>();
	auto* Target = World->SpawnActor<AADCharacterBase>();
	auto* Other = World->SpawnActor<AADCharacterBase>();
	auto* Prediction = Source->GetAttackPredictionComponent();
	const int32 Serial = Source->GetCombatComponent()->NotifyActionStartedWithContext(ADGameplayTags::Ability_CommonAttack_1, UADGameplayAbility_AttackBase::StaticClass());
	auto* Notify = NewObject<UADAnimNotifyState_HitDetection>();
	auto* Second = NewObject<UADAnimNotifyState_HitDetection>();
	FADHitWindowIdentity Future; Future.ActionSerial = Serial; Future.Notify = Notify; Future.Occurrence = 1;
	FADDefenseResult Result; Result.bSucceeded = true;
	FADPredictedHit Hit; Hit.Source = Source; Hit.Window = Future; Result.Hits.Add(Hit);
	Target->GetDefenseComponent()->CommitDefenseResult(Result);
	const auto Actual = Prediction->BeginWindow(Notify, Serial);
	TestTrue(TEXT("尚未开启的预测窗口与真实 Begin 精确对应"), Actual == Future);
	TestTrue(TEXT("匹配窗口被抵消"), Target->GetDefenseComponent()->IsSuppressed(Source, Actual));
	TestFalse(TEXT("不能抵消其他目标的命中"), Other->GetDefenseComponent()->IsSuppressed(Source, Actual));
	TestFalse(TEXT("同动作不同通知仍可命中"), Target->GetDefenseComponent()->IsSuppressed(Source, Prediction->BeginWindow(Second, Serial)));
	Prediction->EndWindow(Actual);
	TestFalse(TEXT("窗口结束即失效"), Prediction->IsWindowLive(Actual));
	const auto Loop = Prediction->BeginWindow(Notify, Serial);
	TestFalse(TEXT("后续循环不能继承弹刀"), Target->GetDefenseComponent()->IsSuppressed(Source, Loop));
	Source->GetCombatComponent()->ResetCombatState();
	TestFalse(TEXT("来源取消清除抵消资格"), Target->GetDefenseComponent()->IsSuppressed(Source, Actual));
	TestFalse(TEXT("零预测时长安全失败"), Target->GetDefenseComponent()->QueryIncomingHits(0).bSucceeded);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADHeldInputLifecycleTest, "ActionDemo.Defense.HeldInputLifecycle", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FADHeldInputLifecycleTest::RunTest(const FString& Parameters)
{
	auto* Queue = NewObject<UADAbilityQueueComponent>();
	const FGameplayTag Tag = ADGameplayTags::Input_Attack_Trigger;
	int32 Releases = 0; bool Cancelled = false; uint64 ReleasedSerial = 0;
	Queue->OnHeldInputReleased.AddLambda([&](FGameplayTag, uint64 Serial, bool bCancel){ ++Releases; Cancelled = bCancel; ReleasedSerial = Serial; });
	Queue->PressInput(Tag); const auto First = Queue->GetHeldInput(Tag);
	Queue->PressInput(Tag); TestEqual(TEXT("持续按住不产生新按压"), Queue->GetHeldInput(Tag).Serial, First.Serial);
	const auto Buffer = Queue->BufferInputTag(Tag); Queue->ConsumeBufferedInputIfRevisionMatches(Buffer);
	TestTrue(TEXT("消费预输入不清除按住事实"), Queue->GetHeldInput(Tag).bHeld);
	Queue->ReleaseInput(Tag, false); Queue->ReleaseInput(Tag, false);
	TestEqual(TEXT("松手只通知一次"), Releases, 1); TestFalse(TEXT("正常松手标识"), Cancelled); TestEqual(TEXT("释放来源"), ReleasedSerial, First.Serial);
	Queue->PressInput(Tag); TestTrue(TEXT("再次按压有新身份"), Queue->GetHeldInput(Tag).Serial > First.Serial);
	Queue->ClearHeldInputs(); TestTrue(TEXT("失焦释放不会冒充弹刀操作"), Cancelled);
	TestFalse(TEXT("清理不残留按住"), Queue->GetHeldInput(Tag).bHeld);
	TestFalse(TEXT("失焦后的迟到 Triggered 不能重新分发"), Queue->TryDispatchHeldInput(Tag));

	// 使用实际输入资产的引擎 Hold 计算，覆盖单击与持续长按，而不是直接伪造 Trigger 意图。
	const auto* Config = LoadObject<UADInputConfigData>(nullptr, TEXT("/Game/ActionDemo/Characters/Feixue/DA_FeixueConfig"));
	if (!TestNotNull(TEXT("Feixue 输入配置"), Config)) return false;
	const auto* Binding = Config->AbilityInputBindings.FindByPredicate([&](const auto& B) { return B.InputTag == Tag; });
	if (!Binding || !Binding->InputAction) return false;
	TestEqual(TEXT("Hold 满足后才分发"), Binding->TriggerEvent, ETriggerEvent::Triggered);
	TestTrue(TEXT("按压去重已开启"), Binding->bTrackHeldInput);
	const UInputTriggerHold* Template = nullptr;
	for (UInputTrigger* Trigger : Binding->InputAction->Triggers) if (auto* Hold = Cast<UInputTriggerHold>(Trigger)) Template = Hold;
	if (!TestNotNull(TEXT("保留原有 Hold 条件"), Template)) return false;
	TestFalse(TEXT("不能使用提前 Completed 的 OneShot"), Template->bIsOneShot);
	auto* Hold = DuplicateObject<UInputTriggerHold>(Template, GetTransientPackage());
	Queue->PressInput(Tag);
	TestEqual(TEXT("短按尚未达到 Trigger 门槛"), Hold->UpdateState(nullptr, FInputActionValue(true), Template->HoldTimeThreshold * .25f), ETriggerState::Ongoing);
	TestFalse(TEXT("Started 未分发战斗意图"), Queue->GetHeldInput(Tag).bDispatched);
	Hold->UpdateState(nullptr, FInputActionValue(false), .01f); Queue->ReleaseInput(Tag, true);
	Queue->PressInput(Tag);
	int32 Dispatches = 0;
	for (int32 Frame = 0; Frame < 120; ++Frame)
	{
		const auto State = Hold->UpdateState(nullptr, FInputActionValue(true), 1.f / 60.f);
		if (State == ETriggerState::Triggered && Queue->TryDispatchHeldInput(Tag)) ++Dispatches;
		if (Frame > 60) TestEqual(TEXT("长按不会提前 Completed"), State, ETriggerState::Triggered);
	}
	TestEqual(TEXT("持续长按只提交一次"), Dispatches, 1);
	TestTrue(TEXT("出招后继续保留按住事实"), Queue->GetHeldInput(Tag).bHeld);
	TestEqual(TEXT("真实松手退出 Triggered"), Hold->UpdateState(nullptr, FInputActionValue(false), .01f), ETriggerState::None);
	Queue->ReleaseInput(Tag, false);
	Queue->PressInput(Tag);
	TestTrue(TEXT("下一次按压可独立提交"), Queue->TryDispatchHeldInput(Tag));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADDefenseGeometryTest, "ActionDemo.Defense.SharedGeometry", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FADDefenseGeometryTest::RunTest(const FString& Parameters)
{
	FADHitVolumeDefinition Def; FADResolvedHitShape Shape;
	const FTransform Owner(FRotator(0,90,0), FVector(10,20,30));
	Def.LocalTransform.SetLocation(FVector(100,0,0));
	auto Missing = [](FName, FTransform&) { return false; };
	TestTrue(TEXT("Root Box 可解析"), FADHitGeometry::Resolve(Def, Owner, FTransform::Identity, Missing, Shape));
	TestTrue(TEXT("局部偏移跟随旋转"), Shape.Transform.GetLocation().Equals(FVector(10,120,30), .01));
	Def.AnchorMode = EADHitAnchorMode::OwnerWorldSnapshot;
	FADHitGeometry::Resolve(Def, Owner, FTransform(FVector(200,0,0)), Missing, Shape);
	TestTrue(TEXT("快照不会跟随当前角色"), Shape.Transform.GetLocation().Equals(FVector(300,0,0)));
	Def.AnchorMode = EADHitAnchorMode::MeshBoneOrSocketFollow;
	TestFalse(TEXT("缺失骨骼不能静默退化为距离判定"), FADHitGeometry::Resolve(Def, Owner, FTransform::Identity, Missing, Shape));
	for (auto Type : { EADHitVolumeShape::Sphere, EADHitVolumeShape::Capsule, EADHitVolumeShape::Box })
	{
		Def.Shape = Type; Def.AnchorMode = EADHitAnchorMode::OwnerRootFollow;
		TestTrue(TEXT("各形状共用解析"), FADHitGeometry::Resolve(Def, Owner, FTransform::Identity, Missing, Shape));
		TestTrue(TEXT("形状有效"), !FADHitGeometry::MakeShape(Def, Shape).IsNearlyZero());
	}
	return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADPredictionIntegrationTest, "ActionDemo.Defense.PredictionIntegration", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FADPredictionIntegrationTest::RunTest(const FString& Parameters)
{
	auto* Data = LoadObject<UADAttackPredictionData>(nullptr, TEXT("/Game/ActionDemo/Enemies/CommonMelee/GAS/DA_Enemy_NormalAttackPrediction"));
	if (!TestNotNull(TEXT("敌人预测缓存"), Data) || !TestTrue(TEXT("缓存与事实源一致"), Data->IsCurrent())) return false;
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	UClass* EnemyClass = LoadClass<AADEnemyCharacter>(nullptr, TEXT("/Game/ActionDemo/Enemies/CommonMelee/Blueprints/BP_EnemyCharacter.BP_EnemyCharacter_C"));
	auto* Source = World->SpawnActor<AADEnemyCharacter>(EnemyClass, FVector::ZeroVector, FRotator::ZeroRotator);
	auto* Target = World->SpawnActor<AADCharacterBase>(FVector(100,0,0), FRotator::ZeroRotator);
	if (!Source || !Target) { World->DestroyWorld(false); return false; }
	Source->GetMesh()->InitAnim(true);
	auto* Anim = Source->GetMesh()->GetAnimInstance();
	if (!TestNotNull(TEXT("敌人动画实例"), Anim)) { World->DestroyWorld(false); return false; }
	UClass* EnemyAbility = LoadClass<UADGameplayAbility_AttackBase>(nullptr, TEXT("/Game/ActionDemo/Enemies/CommonMelee/GAS/GA_Enemy_NormalAttack.GA_Enemy_NormalAttack_C"));
 const int32 Serial = Source->GetCombatComponent()->NotifyActionStartedWithContext(EnemyAbility->GetDefaultObject<UADGameplayAbility_AttackBase>()->AbilityTag, EnemyAbility);
	Source->GetAttackPredictionComponent()->BeginAttack(Data, Serial);
	Anim->Montage_Play(Data->Montage);
	const float Start = Data->Windows[0].Start;
	Anim->Montage_SetPosition(Data->Montage, FMath::Max(0.f, Start - .10f));
	TestFalse(TEXT("窗口外提前操作失败"), Target->GetDefenseComponent()->QueryIncomingHits(.02f).bSucceeded);
	const auto Prediction = Target->GetDefenseComponent()->QueryIncomingHits(.20f);
	TestTrue(TEXT("真实体积即将到达时成功预测"), Prediction.bSucceeded);
	TestFalse(TEXT("只读查询不登记抵消"), !Prediction.Hits.IsEmpty() && Target->GetDefenseComponent()->IsSuppressed(Source, Prediction.Hits[0].Window));
	Target->SetActorLocation(FVector(100,0,1000));
	TestFalse(TEXT("高度不相交不能成功"), Target->GetDefenseComponent()->QueryIncomingHits(.20f).bSucceeded);
	Target->SetActorLocation(FVector(1000,0,0));
	TestFalse(TEXT("挥空不能成功"), Target->GetDefenseComponent()->QueryIncomingHits(.20f).bSucceeded);
	Target->SetActorLocation(FVector(100,0,0));
	Anim->Montage_Pause(Data->Montage);
	TestFalse(TEXT("暂停动画无未来命中"), Target->GetDefenseComponent()->QueryIncomingHits(.20f).bSucceeded);
	Anim->Montage_Resume(Data->Montage);
	const auto Resolved = Target->GetDefenseComponent()->TryResolveDefense(.20f);
	TestTrue(TEXT("登记预测防御成功"), Resolved.bSucceeded);
	TestFalse(TEXT("同窗口不能再次贡献成功"), Target->GetDefenseComponent()->TryResolveDefense(.20f).bSucceeded);
	if (Resolved.bSucceeded)
	{
		const auto& W = Data->Windows[0];
		Anim->Montage_SetPosition(Data->Montage, Start + .001f);
		Source->GetHitDetectionComponent()->BeginHitWindow(1234, Data->Montage, W.Profile, Source->GetMesh(), Data->Montage->Notifies[W.NotifyIndex].NotifyStateClass);
		TestTrue(TEXT("被抵消的真实接触仍消费窗口去重"), Source->GetHitDetectionComponent()->HasHitTarget(Resolved.Hits[0].Window, Target));
	}
	Source->GetCombatComponent()->ResetCombatState();
	World->DestroyWorld(false);
	return true;
}
#endif
