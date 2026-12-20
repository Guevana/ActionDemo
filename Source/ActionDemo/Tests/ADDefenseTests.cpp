#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Components/Combat/ADAttackPredictionComponent.h"
#include "Components/Combat/ADDefenseComponent.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Components/Combat/ADHitGeometry.h"
#include "Components/Input/ADAbilityQueueComponent.h"
#include "Character/Base/ADCharacterBase.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_AttackBase.h"
#include "Animation/Notifies/ADAnimNotifyState_HitDetection.h"
#include "Core/Tags/ADGameplayTags.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Animation/AnimInstance.h"
#include "Animation/Notifies/ADAnimNotifyState_AttackArmor.h"
#include "Animation/Notifies/ADAnimNotifyState_ComboWindow.h"
#include "Components/Combat/ADEnemyHitReactionComponent.h"
#include "Animation/Notifies/ADAnimNotifyState_MotionWarping.h"
#include "MotionWarpingComponent.h"
#include "RootMotionModifier.h"
#include "Animation/AnimMontage.h"
#include "Animation/ActiveMontageInstanceScope.h"
#include "Animation/AnimNotifyQueue.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Misc/ScopeExit.h"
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
	auto* ComboData = LoadObject<UADAttackPredictionData>(nullptr, TEXT("/Game/ActionDemo/Enemies/EliteSwordsman/GAS/PD_Elite_Combo3"));
	if (!TestTrue(TEXT("三刀预测缓存有效"), ComboData && ComboData->IsCurrent() && ComboData->Windows.Num() == 3)) return false;
	auto* Corrupt = DuplicateObject<UADAttackPredictionData>(ComboData, GetTransientPackage());
	Corrupt->Windows.Pop();
	TestFalse(TEXT("指纹一致但漏刀的缓存必须失效"), Corrupt->IsCurrent());
	Corrupt->Windows.Add(ComboData->Windows.Last());
	Corrupt->Windows[1] = ComboData->Windows[0];
	TestFalse(TEXT("重复首刀不能替代中间一刀"), Corrupt->IsCurrent());
	Corrupt->Windows[1] = ComboData->Windows[1];
	Corrupt->Windows[0].Start += .001f;
	Corrupt->Windows[0].Samples[0].Time = Corrupt->Windows[0].Start;
	TestFalse(TEXT("缓存起点与通知时间不一致时必须失效"), Corrupt->IsCurrent());

	Corrupt->Windows[0] = ComboData->Windows[0];
	auto& Samples = Corrupt->Windows[0].Samples;
	Samples.RemoveAt(1, Samples.Num() - 2);
	TestFalse(TEXT("仅保留首尾姿态不能跳过整段采样"), Corrupt->IsCurrent());
	Corrupt->Windows[0] = ComboData->Windows[0];
	Corrupt->Windows[0].Samples[0].Anchors[0].SetRotation(FQuat(0., 0., 0., 0.));
	TestFalse(TEXT("未归一化的骨骼旋转必须被拒绝"), Corrupt->IsCurrent());

	const auto& Window = ComboData->Windows[0];
	FTransform Anchor;
	TestFalse(TEXT("不存在的锚点不可采样"), Window.SampleAnchor(Window.Start, INDEX_NONE, false, Anchor));
	TestTrue(TEXT("窗口首尾使用对应端点"),
		Window.SampleAnchor(Window.Start, 0, false, Anchor) && Anchor.Equals(Window.Samples[0].Anchors[0])
		&& Window.SampleAnchor(Window.End, 0, false, Anchor) && Anchor.Equals(Window.Samples.Last().Anchors[0]));
	const auto& A = Window.Samples[0];
	const auto& B = Window.Samples[1];
	TestTrue(TEXT("相邻姿态之间按动画时间插值"),
		Window.SampleAnchor((A.Time + B.Time) * .5f, 0, false, Anchor)
		&& Anchor.GetLocation().Equals((A.Anchors[0].GetLocation() + B.Anchors[0].GetLocation()) * .5, .01));

	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	ON_SCOPE_EXIT { GEngine->DestroyWorldContext(World); World->DestroyWorld(false); };
	UClass* EnemyClass = LoadClass<AADEnemyCharacter>(nullptr, TEXT("/Game/ActionDemo/Enemies/CommonMelee/Blueprints/BP_EnemyCharacter.BP_EnemyCharacter_C"));
	auto* Source = World->SpawnActor<AADEnemyCharacter>(EnemyClass, FVector::ZeroVector, FRotator::ZeroRotator);
	auto* Target = World->SpawnActor<AADCharacterBase>(FVector(100,0,0), FRotator::ZeroRotator);
	if (!Source || !Target) return false;
	Source->GetMesh()->InitAnim(true);
	auto* Anim = Source->GetMesh()->GetAnimInstance();
	if (!TestNotNull(TEXT("敌人动画实例"), Anim)) return false;
	UClass* EnemyAbility = LoadClass<UADGameplayAbility_AttackBase>(nullptr, TEXT("/Game/ActionDemo/Enemies/CommonMelee/GAS/GA_Enemy_NormalAttack.GA_Enemy_NormalAttack_C"));
	if (!TestNotNull(TEXT("普通攻击能力"), EnemyAbility)) return false;
	const int32 Serial = Source->GetCombatComponent()->NotifyActionStartedWithContext(EnemyAbility->GetDefaultObject<UADGameplayAbility_AttackBase>()->AbilityTag, EnemyAbility);
	Source->GetAttackPredictionComponent()->BeginAttack(Data, Serial);
	Anim->Montage_Play(Data->Montage);
	auto* First = Anim->GetActiveInstanceForMontage(Data->Montage);
	if (!TestNotNull(TEXT("首次 Montage 播放"), First)) return false;
	Source->GetCombatComponent()->RegisterActionMontageInstance(Serial, First->GetInstanceID());
	FAnimNotifyEventReference Stale;
	Stale.AddContextData<UE::Anim::FAnimNotifyMontageInstanceContext>(First->GetInstanceID());
	Stale.SetNotifyInstanceID(101);
	Anim->Montage_Play(Data->Montage);
	auto* Second = Anim->GetActiveInstanceForMontage(Data->Montage);
	if (!TestNotNull(TEXT("同一 Montage 再次播放"), Second)) return false;
	auto* Combo = NewObject<UADAnimNotifyState_ComboWindow>();
	Combo->NotifyBegin(Source->GetMesh(), Data->Montage, .2f, Stale);
	TestFalse(TEXT("同资产旧播放的 Begin 必须被拦截"), Source->GetCombatComponent()->GetCombatSnapshot().bInComboWindow);
	FAnimNotifyEventReference Current;
	Current.AddContextData<UE::Anim::FAnimNotifyMontageInstanceContext>(Second->GetInstanceID());
	Current.SetNotifyInstanceID(102);
	Combo->NotifyBegin(Source->GetMesh(), Data->Montage, .2f, Current);
	TestFalse(TEXT("未登记的同资产新播放不能借用当前攻击"), Source->GetCombatComponent()->GetCombatSnapshot().bInComboWindow);
	Anim->Montage_SetPosition(Data->Montage, FMath::Max(0.f, Data->Windows[0].Start - .1f));
	TestFalse(TEXT("未登记的重播不能被预测为来袭"), Target->GetDefenseComponent()->QueryIncomingHits(.2f).bSucceeded);
	auto* Warp = NewObject<UADAnimNotifyState_MotionWarping>();
	auto AddWarp = [&] { return Warp->AddRootMotionModifier(Source->GetMotionWarpingComponent(), Data->Montage, 0.f, .1f); };
	TestNull(TEXT("未登记的重播不得创建位移或碰撞窗口"), AddWarp());
	Source->GetCombatComponent()->RegisterActionMontageInstance(Serial, Second->GetInstanceID());
	TestNotNull(TEXT("登记的动作可创建位移窗口"), AddWarp());

	// 附属网格即使转发完全相同的通知上下文，也不能借用角色主网格的身份。
	auto* SecondaryMesh = NewObject<USkeletalMeshComponent>(Source);
	auto* Armor = NewObject<UADAnimNotifyState_AttackArmor>();
	auto* Reaction = Source->GetEnemyHitReactionComponent();
	TestEqual(TEXT("附属网格属于同一个角色"), SecondaryMesh->GetOwner(), static_cast<AActor*>(Source));
	Armor->NotifyBegin(SecondaryMesh, Data->Montage, .2f, Current);
	TestFalse(TEXT("副网格不能开启霸体"), Reaction->HasAttackArmor());
	Armor->NotifyBegin(Source->GetMesh(), Data->Montage, .2f, Current);
	TestTrue(TEXT("主网格可以开启霸体"), Reaction->HasAttackArmor());
	Armor->NotifyEnd(SecondaryMesh, Data->Montage, Current);
	TestTrue(TEXT("副网格不能关闭主网格霸体"), Reaction->HasAttackArmor());
	Armor->NotifyEnd(Source->GetMesh(), Data->Montage, Current);
	TestFalse(TEXT("主网格回收自身霸体"), Reaction->HasAttackArmor());
	Combo->NotifyBegin(SecondaryMesh, Data->Montage, .2f, Current);
	TestFalse(TEXT("副网格不能开启连段窗口"), Source->GetCombatComponent()->GetCombatSnapshot().bInComboWindow);
	Combo->NotifyBegin(Source->GetMesh(), Data->Montage, .2f, Current);
	Combo->NotifyEnd(SecondaryMesh, Data->Montage, Current);
	TestTrue(TEXT("副网格不能关闭主网格连段窗口"), Source->GetCombatComponent()->GetCombatSnapshot().bInComboWindow);
	Combo->NotifyEnd(Source->GetMesh(), Data->Montage, Stale);
	TestTrue(TEXT("当前播放的窗口不受旧 End 影响"), Source->GetCombatComponent()->GetCombatSnapshot().bInComboWindow);
	Combo->NotifyEnd(Source->GetMesh(), Data->Montage, Current);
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
	auto* Wall = World->SpawnActor<AActor>();
	auto* Blocker = NewObject<UBoxComponent>(Wall);
	Wall->SetRootComponent(Blocker);
	Blocker->SetBoxExtent(FVector(4., 200., 400.));
	Blocker->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Blocker->SetCollisionResponseToAllChannels(ECR_Ignore);
	Blocker->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Blocker->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	Blocker->RegisterComponent();
	Wall->SetActorLocation(FVector(55., 0., 0.));
	FCollisionQueryParams WallCheck(SCENE_QUERY_STAT(ADPredictionWallTest), false, Source);
	WallCheck.AddIgnoredActor(Target);
	TestTrue(TEXT("障碍物确实位于攻击者与防御者之间"), World->LineTraceTestByChannel(
		Source->GetActorLocation(), Target->GetActorLocation(), ECC_Visibility, WallCheck));
	TestFalse(TEXT("遮挡阻断攻击者到防御者的预测连线"), Target->GetDefenseComponent()->QueryIncomingHits(.2f).bSucceeded);
	TestTrue(TEXT("预测没有移动攻击者"), Source->GetActorLocation().IsNearlyZero());
	Blocker->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Wall->SetActorLocation(FVector(85., 0., 0.));
	TestFalse(TEXT("仅挡视线时，根运动尚未越过的遮挡仍然有效"), Target->GetDefenseComponent()->QueryIncomingHits(.14f).bSucceeded);
	Blocker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TestTrue(TEXT("移除遮挡后相同时段恢复可见命中"), Target->GetDefenseComponent()->QueryIncomingHits(.14f).bSucceeded);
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

	// 复制动作与通知，只在临时缓存上构造开窗时冻结的目标范围攻击。
	auto* Copy = DuplicateObject<UADAttackPredictionData>(Data, GetTransientPackage());
	auto* Montage = DuplicateObject<UAnimMontage>(Data->Montage.Get(), GetTransientPackage());
	Copy->Montage = Montage;
	auto& W = Copy->Windows[0];
	auto* Notify = NewObject<UADAnimNotifyState_HitDetection>(Montage);
	Montage->Notifies[W.NotifyIndex].NotifyStateClass = Notify;
	auto* Profile = NewObject<UADHitDetectionProfile>();
	Profile->Volumes.SetNum(W.Profile->Volumes.Num());
	for (auto& Def : Profile->Volumes)
	{
		Def.AnchorMode = EADHitAnchorMode::LockedTargetWorldSnapshot;
		Def.Shape = EADHitVolumeShape::Sphere;
		Def.SphereRadius = 100.f;
	}
	W.Profile = Profile;
	Notify->HitProfile = Profile;
	Copy->SourceFingerprint = UADAttackPredictionData::ComputeFingerprint(Montage);
	TestTrue(TEXT("目标快照预测缓存可用"), Copy->IsCurrent());
	auto* Attack = GetMutableDefault<UADGameplayAbility_AttackBase>();
	auto* Action = NewObject<UADCombatActionData>();
	TGuardValue<TObjectPtr<UADCombatActionData>> RestoreData(Attack->ActionData, Action);
	Action->AttackMontage = Montage;
	Action->AttackPredictionData = Copy;
	const FVector Area(400., 0., 0.);
	auto* AreaTarget = World->SpawnActor<AADCharacterBase>(Area, FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("范围攻击的原始定位目标"), AreaTarget)) return false;
	AreaTarget->SetActorEnableCollision(false);
	auto* Combat = Source->GetCombatComponent();
	auto* Detection = Source->GetHitDetectionComponent();
	const int32 NewSerial = Combat->NotifyActionStartedWithContext(ADGameplayTags::Ability_CommonAttack_1, Attack->GetClass(), AreaTarget);
	Anim->Montage_Play(Montage);
	auto* Playing = Anim->GetActiveInstanceForMontage(Montage);
	if (!TestNotNull(TEXT("范围攻击播放"), Playing)) return false;
	Combat->RegisterActionMontageInstance(NewSerial, Playing->GetInstanceID());
	Anim->Montage_SetPosition(Montage, W.Start + .001f);
	Detection->BeginHitWindow(1235, Montage, Profile, Source->GetMesh(), Notify);
	TestTrue(TEXT("原范围定位角色销毁成功"), AreaTarget->Destroy());
	TestNull(TEXT("已无可查询的定位角色"), Combat->GetCurrentActionTargetCharacter());
	Target->SetActorLocation(Area);
	const auto Incoming = Target->GetDefenseComponent()->TryResolveDefense(.01f);
	TestTrue(TEXT("原目标销毁后，进入已冻结范围的角色仍可防御"), Incoming.bSucceeded);
	FADHitWindowIdentity Identity;
	Identity.ActionSerial = NewSerial;
	Identity.Notify = Notify;
	Identity.Occurrence = 1;
	Detection->UpdateHitWindow(1235, Montage, .01f);
	TestTrue(TEXT("真实命中在已冻结范围发生"), Detection->HasHitTarget(Identity, Target));
	Detection->EndHitWindow(1235, Montage);

	// 开窗缺目标时体积已禁用。动作随后得到目标也不能让预测使用默认原点。
	Target->SetActorLocation(FVector(100., 0., 0.));
	Detection->BeginHitWindow(1236, Montage, Profile, Source->GetMesh(), Notify);
	Combat->SetCurrentActionTarget(NewSerial, Target);
	TestFalse(TEXT("禁用的快照体积不可预测为来袭"), Target->GetDefenseComponent()->QueryIncomingHits(.01f).bSucceeded);
	Identity.Occurrence = 2;
	Detection->UpdateHitWindow(1236, Montage, .01f);
	TestFalse(TEXT("真实禁用体积无法命中"), Detection->HasHitTarget(Identity, Target));
	Detection->EndHitWindow(1236, Montage);
	Combat->ResetCombatState();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADMultiSourcePredictionTest, "ActionDemo.Defense.MultiSourcePrediction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FADMultiSourcePredictionTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	auto* Target = World->SpawnActor<AADCharacterBase>();
	auto* Class = LoadClass<AADEnemyCharacter>(nullptr,
		TEXT("/Game/ActionDemo/Enemies/CommonMelee/Blueprints/BP_EnemyCharacter.BP_EnemyCharacter_C"));
	auto* GA = LoadClass<UADGameplayAbility_AttackBase>(nullptr,
		TEXT("/Game/ActionDemo/Enemies/CommonMelee/GAS/GA_Enemy_NormalAttack.GA_Enemy_NormalAttack_C"));
	if (!TestNotNull(TEXT("防御者"), Target) || !TestNotNull(TEXT("普通敌人类"), Class) || !TestNotNull(TEXT("攻击 GA"), GA))
	{
		return false;
	}
	const auto* Ability = GA->GetDefaultObject<UADGameplayAbility_AttackBase>();
	auto* Data = Ability->ActionData ? Ability->ActionData->AttackPredictionData.Get() : nullptr;
	if (!TestTrue(TEXT("普通攻击预测可用"), Data && Data->IsCurrent())) return false;
	auto* Defense = Target->GetDefenseComponent();
	TArray<AADEnemyCharacter*> Enemies;
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (int32 Count : {1, 3, 8})
	{
		while (Enemies.Num() < Count)
		{
			const FRotator Rotation(0., Enemies.Num() * 45., 0.);
			auto* Enemy = World->SpawnActor<AADEnemyCharacter>(Class, -Rotation.Vector() * 120., Rotation, Spawn);
			if (!TestNotNull(TEXT("来袭角色"), Enemy)) return false;
			Enemy->GetMesh()->InitAnim(true);
			auto* Anim = Enemy->GetMesh()->GetAnimInstance();
			if (!TestNotNull(TEXT("来袭动画"), Anim)) return false;
			auto* Combat = Enemy->GetCombatComponent();
			const int32 Serial = Combat->NotifyActionStartedWithContext(Ability->AbilityTag, GA);
			Anim->Montage_Play(Data->Montage);
			const auto* Instance = Anim->GetActiveInstanceForMontage(Data->Montage);
			if (!TestNotNull(TEXT("来袭播放实例"), Instance)) return false;
			Combat->RegisterActionMontageInstance(Serial, Instance->GetInstanceID());
			Anim->Montage_SetPosition(Data->Montage, FMath::Max(0.f, Data->Windows[0].Start - .1f));
			Enemies.Add(Enemy);
		}

		if (Count == 1)
		{
			// 查询末端小于当前 Montage 位置的浮点精度，不能在原地反复提取根运动。
			auto* Enemy = Enemies[0];
			auto* Anim = Enemy->GetMesh()->GetAnimInstance();
			const float SavedPosition = Anim->Montage_GetPosition(Data->Montage);
			int32 MaxSteps = 0;
			for (const float Start : {.05f, .1f, .2f, .3f, .5f})
			{
				Anim->Montage_SetPosition(Data->Montage, Start);
				TArray<FADPredictedHit> PredictedHits;
				FString Reason;
				const int32 Steps = Enemy->GetAttackPredictionComponent()->Query(Target, .2f, PredictedHits, Reason);
				MaxSteps = FMath::Max(MaxSteps, Steps);
				TestTrue(TEXT("只读查询不推进真实播放位置"), Anim->Montage_GetPosition(Data->Montage) == Start);
				for (const auto& Hit : PredictedHits)
				{
					TestTrue(TEXT("接触时间不超出查询区间"), Hit.TimeToImpact >= 0.f && Hit.TimeToImpact <= .2f);
				}
			}
			Anim->Montage_SetPosition(Data->Montage, SavedPosition);
			AddInfo(FString::Printf(TEXT("Prediction horizon=0.20s maxSteps=%d"), MaxSteps));
			int32 StepBudget = FMath::CeilToInt(.2f * UADAttackPredictionData::BaseSampleRate) + 2;
			for (const auto& Window : Data->Windows)
			{
				StepBudget += 2 + Window.Samples.Num();
			}
			TestTrue(TEXT("普通攻击查询在轨迹采样预算内收敛"), MaxSteps > 0 && MaxSteps <= StepBudget);

			// 开窗时目标已在判定体内。动画时间差要换成游戏秒，不能忽略资产倍率与角色慢放。
			const float SavedRate = Anim->Montage_GetPlayRate(Data->Montage);
			const float SavedDilation = Enemy->CustomTimeDilation;
			for (const float Dilation : {1.f, .35f})
			{
				Enemy->CustomTimeDilation = Dilation;
				for (const float Rate : {.5f, 1.f, 1.5f, 2.f})
				{
					Anim->Montage_SetPlayRate(Data->Montage, Rate);
					const float Lead = (Data->Windows[0].Start - SavedPosition) / (Rate * Data->Montage->RateScale * Dilation);
					TestFalse(TEXT("窗口起点之前不报告命中"), Defense->QueryIncomingHits(Lead - .001f).bSucceeded);
					const auto Edge = Defense->QueryIncomingHits(Lead);
					TestTrue(FString::Printf(TEXT("预测末端开窗接触 Rate=%.2f Dilation=%.2f Lead=%.9f"), Rate, Dilation, Lead),
						Edge.Hits.Num() == 1 && FMath::IsNearlyEqual(Edge.Hits[0].TimeToImpact, Lead, KINDA_SMALL_NUMBER)
						&& Edge.Hits[0].TimeToImpact <= Lead);
				}
			}
			Enemy->CustomTimeDilation = SavedDilation;
			Anim->Montage_SetPlayRate(Data->Montage, SavedRate);
		}

		const auto First = Defense->QueryIncomingHits(.2f);
		TestEqual(TEXT("含背后来袭，所有来源独立命中"), First.Hits.Num(), Count);
		TArray<double> Milliseconds;
		Milliseconds.Reserve(64);
		for (int32 I = 0; I < 64; ++I)
		{
			const double Start = FPlatformTime::Seconds();
			const auto Result = Defense->QueryIncomingHits(.2f);
			Milliseconds.Add((FPlatformTime::Seconds() - Start) * 1000.);
			if (Result.Hits.Num() != Count)
			{
				AddError(TEXT("只读查询漏判或改变了抵消状态"));
				return false;
			}
			for (int32 J = 1; J < Result.Hits.Num(); ++J)
			{
				if (Result.Hits[J - 1].TimeToImpact > Result.Hits[J].TimeToImpact)
				{
					AddError(TEXT("多来源预测未按最早接触排序"));
					return false;
				}
			}
		}
		Milliseconds.Sort();
		AddInfo(FString::Printf(TEXT("Prediction sources=%d samples=64 horizon=0.20s p50=%.3fms p95=%.3fms max=%.3fms"),
			Count, Milliseconds[31], Milliseconds[60], Milliseconds.Last()));
	}
	const auto Ready = Defense->QueryIncomingHits(.2f);
	Enemies[0]->GetCombatComponent()->ResetCombatState();
	const auto Committed = Defense->CommitDefenseResult(Ready);
	TestEqual(TEXT("在查询与提交之间取消的来源不参加抵消"), Committed.Hits.Num(), 7);
	TestFalse(TEXT("所有剩余来源都已抵消"), Defense->QueryIncomingHits(.2f).bSucceeded);
	TestFalse(TEXT("同一结果不能再次提供时间奖励"), Defense->CommitPerfectDodge(Ready, .2f, .35f).bSucceeded);
	return true;
}
#endif
