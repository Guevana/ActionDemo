// 战斗自动化测试，覆盖动作 Serial、窗口计数、取消规则、输入缓冲和临时世界的碰撞集成。
// 运行方式：编辑器 Session Frontend，或命令行
//   UnrealEditor-Cmd <uproject> -ExecCmds="Automation RunTests ActionDemo; Quit" -Unattended -NullRHI -NoSound -NoSplash

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/Abilities/ADGameplayAbility_AttackBase.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_ReceiveHit.h"
#include "AbilitySystem/ADAbilitySystemComponent.h"
#include "AbilitySystem/Attributes/ADBaseAttributeSet.h"
#include "AbilitySystem/Data/ADCombatActionData.h"
#include "AbilitySystem/Effects/ADDamageExecutionCalculation.h"
#include "AbilitySystem/Effects/ADGameplayEffect_Damage.h"
#include "Animation/AnimMontage.h"
#include "Animation/Notifies/ADAnimNotifyState_HitDetection.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Components/Combat/ADAerialCombatTypes.h"
#include "Components/Combat/ADCombatHitTypes.h"
#include "Components/Combat/ADHitDetectionComponent.h"
#include "Components/Combat/ADMotionWarpingCollisionScopeComponent.h"
#include "Components/Camera/ADLockOnFramingMath.h"
#include "Components/Camera/ADCombatSequenceComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/BoxComponent.h"
#include "Components/Input/ADAbilityQueueComponent.h"
#include "Character/Base/ADCharacterBase.h"
#include "Character/Enemy/ADEnemyCharacter.h"
#include "Character/Enemy/ADEnemyHitReactionTypes.h"
#include "Character/Enemy/ADEnemyHitReactionConfigData.h"
#include "Components/Combat/ADEnemyHitReactionComponent.h"
#include "Core/Tags/ADGameplayTags.h"
#include "Engine/World.h"
#include "Game/ADPlayerMovementMath.h"
#include "Misc/ScopeExit.h"
#include "Components/Camera/ADCameraFrameRig.h"
#include "Core/CameraEvaluationContext.h"
#include "Core/CameraRigAsset.h"
#include "Core/CameraRigEvaluationInfo.h"
#include "Core/CameraSystemEvaluator.h"
#include "Nodes/Blends/LinearBlendCameraNode.h"
#include "Nodes/Common/OffsetCameraNode.h"
#include "RootMotionModifier_SkewWarp.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FADCameraFrameRigIsolationTest,
	"ActionDemo.Camera.CameraFrame.RigIsolation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FADCameraFrameRigIsolationTest::RunTest(const FString& Parameters)
{
	using namespace UE::Cameras;
	UCameraRigAsset* Rig = NewObject<UCameraRigAsset>();
	Rig->RootNode = NewObject<UOffsetCameraNode>(Rig);
	UCameraRigTransition* Exit = NewObject<UCameraRigTransition>(Rig);
	Exit->Blend = NewObject<ULinearBlendCameraNode>(Exit);
	Rig->ExitTransitions.Add(Exit);
	Rig->BuildCameraRig();

	TSharedRef<FCameraSystemEvaluator> Evaluator = MakeShared<FCameraSystemEvaluator>();
	Evaluator->Initialize();
	TSharedRef<FCameraEvaluationContext> Context = MakeShared<FCameraEvaluationContext>();
	FRootCameraNodeEvaluator& Root = *Evaluator->GetRootNodeEvaluator();
	const FCameraRigInstanceID First = ADCameraFrameRig::Activate(Root, Context, Rig, 0);
	const FCameraRigInstanceID Overlapping = ADCameraFrameRig::Activate(Root, Context, Rig, 0);
	TestTrue(TEXT("首次启动有效"), First.IsValid());
	TestTrue(TEXT("旧通知结束前，相同 Rig 也必须创建独立实例"), Overlapping.IsValid() && Overlapping != First);

	FDeactivateCameraRigParams Stop;
	Stop.InstanceID = First;
	Root.DeactivateCameraRig(Stop);
	FCameraRigEvaluationInfo FadingInfo;
	Root.GetCameraRigInfo(First, FadingInfo);
	TestTrue(TEXT("非立即停止保留旧 Rig 淡出"), FadingInfo.CameraRig == Rig);
	const FCameraRigInstanceID DuringFade = ADCameraFrameRig::Activate(Root, Context, Rig, 0);
	TestTrue(TEXT("旧 Rig 淡出期间可再次启动同一 Rig"),
		DuringFade.IsValid() && DuringFade != First && DuringFade != Overlapping);

	Stop.bDeactiveImmediately = true;
	Root.DeactivateCameraRig(Stop);
	FCameraRigEvaluationInfo RemovedInfo;
	Root.GetCameraRigInfo(First, RemovedInfo);
	TestTrue(TEXT("按旧句柄清理仅移除旧实例"), RemovedInfo.CameraRig == nullptr);
	for (FCameraRigInstanceID Remaining : {Overlapping, DuringFade})
	{
		FCameraRigEvaluationInfo Info;
		Root.GetCameraRigInfo(Remaining, Info);
		TestTrue(TEXT("新实例仍留在 GCS 栈中"), Info.CameraRig == Rig);
	}
	Root.DeactivateAllCameraRigs(Context, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FADCombatSequenceRuntimeRulesTest,
	"ActionDemo.Camera.CombatSequence.RuntimeRules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FADCombatSequenceRuntimeRulesTest::RunTest(const FString& Parameters)
{
	const FTransform Initial(FRotator(0.0f, 35.0f, 0.0f), FVector(10.0f, 20.0f, 30.0f));
	const FTransform Current(FRotator(0.0f, 120.0f, 0.0f), FVector(100.0f, 200.0f, 300.0f));
	const FTransform FollowLocation = UADCombatSequenceComponent::ResolveOriginTransform(
		EADCombatSequenceOriginPolicy::FollowLocation, Initial, Current);
	TestEqual(TEXT("FollowLocation 应跟随角色位置"), FollowLocation.GetLocation(), Current.GetLocation());
	TestTrue(TEXT("FollowLocation 应冻结启动旋转"), FollowLocation.GetRotation().Equals(Initial.GetRotation()));
	TestTrue(TEXT("SnapshotTransform 应保持初始变换"),
		UADCombatSequenceComponent::ResolveOriginTransform(
			EADCombatSequenceOriginPolicy::SnapshotTransform, Initial, Current).Equals(Initial));
	TestTrue(TEXT("FollowTransform 应完整跟随角色"),
		UADCombatSequenceComponent::ResolveOriginTransform(
			EADCombatSequenceOriginPolicy::FollowTransform, Initial, Current).Equals(Current));

	TestEqual(TEXT("0.1 世界慢放应获得十倍 Owner 补偿"),
		UADCombatSequenceComponent::ResolveCompensatedCustomTimeDilation(1.0f, 1.0f, 0.1f), 10.0f);
	TestEqual(TEXT("无世界慢放时应恢复进入前 CustomTimeDilation"),
		UADCombatSequenceComponent::ResolveCompensatedCustomTimeDilation(0.75f, 1.0f, 1.0f), 0.75f);

	UAnimMontage* SourceAnimation = NewObject<UAnimMontage>();
	UAnimMontage* OtherAnimation = NewObject<UAnimMontage>();
	const FGameplayTag ActionTag = ADGameplayTags::Ability_StyleSwitch_EnterBurst;
	TestTrue(TEXT("完整实例上下文应匹配"), UADCombatSequenceComponent::MatchesInstanceContext(
		7, SourceAnimation, ActionTag, 42, 7, SourceAnimation, ActionTag, 42));
	TestFalse(TEXT("过期 Serial 不得匹配新动作"), UADCombatSequenceComponent::MatchesInstanceContext(
		7, SourceAnimation, ActionTag, 42, 7, SourceAnimation, ActionTag, 41));
	TestFalse(TEXT("迟到 NotifyEnd 的实例 ID 不得匹配"), UADCombatSequenceComponent::MatchesInstanceContext(
		7, SourceAnimation, ActionTag, 42, 6, SourceAnimation, ActionTag, 42));
	TestFalse(TEXT("不同来源动画不得匹配"), UADCombatSequenceComponent::MatchesInstanceContext(
		7, SourceAnimation, ActionTag, 42, 7, OtherAnimation, ActionTag, 42));

	UADCombatSequenceComponent* Component = NewObject<UADCombatSequenceComponent>();
	Component->ResetCombatSequence();
	Component->ResetCombatSequence();
	TestFalse(TEXT("重复清理必须保持幂等"), Component->IsCombatSequenceActive());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FADLockOnFramingMathTest,
	"ActionDemo.Camera.LockOnFraming",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FADLockOnFramingMathTest::RunTest(const FString& Parameters)
{
	const FADLockOnScreenSafeZone SafeZone;

	const FVector2d InsideScreenPosition(0.50, 0.50);
	TestTrue(TEXT("安全区内不应请求镜头修正"), FADLockOnFramingMath::IsInsideSafeZone(InsideScreenPosition, SafeZone));
	TestEqual(TEXT("安全区内位置保持不变"),
		FADLockOnFramingMath::ClampToSafeZone(InsideScreenPosition, SafeZone),
		InsideScreenPosition);

	TestEqual(TEXT("左侧越界应钳到左边界"),
		FADLockOnFramingMath::ClampToSafeZone(FVector2d(0.10, 0.50), SafeZone), FVector2d(0.30, 0.50));
	TestEqual(TEXT("右侧越界应钳到右边界"),
		FADLockOnFramingMath::ClampToSafeZone(FVector2d(0.90, 0.50), SafeZone), FVector2d(0.70, 0.50));
	TestEqual(TEXT("上侧越界应钳到上边界"),
		FADLockOnFramingMath::ClampToSafeZone(FVector2d(0.50, 0.10), SafeZone), FVector2d(0.50, 0.32));
	TestEqual(TEXT("下侧越界应钳到下边界"),
		FADLockOnFramingMath::ClampToSafeZone(FVector2d(0.50, 0.90), SafeZone), FVector2d(0.50, 0.68));
	TestEqual(TEXT("左上角越界应分别钳到最近边界"),
		FADLockOnFramingMath::ClampToSafeZone(FVector2d(0.10, 0.10), SafeZone), FVector2d(0.30, 0.32));
	TestEqual(TEXT("右下角越界应分别钳到最近边界"),
		FADLockOnFramingMath::ClampToSafeZone(FVector2d(0.90, 0.90), SafeZone), FVector2d(0.70, 0.68));

	const FRotator3d SaturatedRotation = FADLockOnFramingMath::AccumulateWithPitchLimit(
		FRotator3d(18.0, 10.0, 0.0), FRotator3d(8.0, 15.0, 0.0), 20.0);
	TestEqual(TEXT("Pitch 必须在正向上限饱和"), SaturatedRotation.Pitch, 20.0);
	TestEqual(TEXT("Pitch 饱和后 Yaw 仍继续累积"), SaturatedRotation.Yaw, 25.0);
	TestEqual(TEXT("镜头修正不得引入 Roll"), SaturatedRotation.Roll, 0.0);
	TestEqual(TEXT("负向 Pitch 也必须饱和"),
		FADLockOnFramingMath::AccumulateWithPitchLimit(FRotator3d(-18.0, 0.0, 0.0), FRotator3d(-8.0, 0.0, 0.0), 20.0).Pitch,
		-20.0);

	TestEqual(TEXT("后方软区内不应修正"),
		FADLockOnFramingMath::CalculateRearYawCorrection(150.0, 180.0, 1.0 / 60.0, 45.0, 75.0, 240.0),
		0.0);
	TestEqual(TEXT("超过软区时按最大角速度渐进追随"),
		FADLockOnFramingMath::CalculateRearYawCorrection(120.0, 180.0, 1.0 / 60.0, 45.0, 75.0, 240.0),
		4.0);
	TestEqual(TEXT("超过右侧硬边界时当帧钳回 75 度"),
		FADLockOnFramingMath::CalculateRearYawCorrection(60.0, 180.0, 0.0, 45.0, 75.0, 240.0),
		45.0);
	TestEqual(TEXT("超过左侧硬边界时保持负向修正"),
		FADLockOnFramingMath::CalculateRearYawCorrection(-60.0, -180.0, 0.0, 45.0, 75.0, 240.0),
		-45.0);
	TestEqual(TEXT("180 度等距时沿用上一帧负向"),
		FADLockOnFramingMath::CalculateRearYawCorrection(0.0, 180.0, 0.0, 45.0, 75.0, 240.0, -1.0),
		-105.0);
	bool bAcceptedCurrentDirection = false;
	TestTrue(TEXT("贴身时应复用最后稳定方向"),
		FADLockOnFramingMath::ResolveStableRearReferenceDirection(
			FVector2d(-10.0, 0.0), 50.0, FVector2d(0.0, 1.0), true, FVector2d(1.0, 0.0), bAcceptedCurrentDirection)
			.Equals(FVector2d(0.0, 1.0), UE_DOUBLE_SMALL_NUMBER));
	TestFalse(TEXT("贴身复用不得把不稳定方向登记为新方向"), bAcceptedCurrentDirection);
	TestTrue(TEXT("首次锁定即重合时应使用玩家朝向回退"),
		FADLockOnFramingMath::ResolveStableRearReferenceDirection(
			FVector2d::Zero(), 50.0, FVector2d::Zero(), false, FVector2d(-1.0, 0.0), bAcceptedCurrentDirection)
			.Equals(FVector2d(-1.0, 0.0), UE_DOUBLE_SMALL_NUMBER));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FADLockOnCameraRelativeMovementTest,
	"ActionDemo.Movement.LockOnCameraRelative",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FADLockOnCameraRelativeMovementTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("锁定且 Walk 时应使用锁定映射"),
		FADPlayerMovementMath::ShouldUseLockOnWalkControl(true, false));
	TestFalse(TEXT("锁定但 Sprint 时应绕过锁定映射并停止面向目标"),
		FADPlayerMovementMath::ShouldUseLockOnWalkControl(true, true));
	TestFalse(TEXT("非锁定 Walk 不应使用锁定映射"),
		FADPlayerMovementMath::ShouldUseLockOnWalkControl(false, false));
	TestFalse(TEXT("非锁定 Sprint 不应使用锁定映射"),
		FADPlayerMovementMath::ShouldUseLockOnWalkControl(false, true));
	TestTrue(TEXT("锁定 Locomotion 且未 Sprint 时应面向目标"),
		FADPlayerMovementMath::ShouldFaceLockOnTarget(true, false, false));
	TestFalse(TEXT("锁定 Sprint 时不应面向目标"),
		FADPlayerMovementMath::ShouldFaceLockOnTarget(true, true, false));
	TestFalse(TEXT("锁定 Montage 播放期间不应面向目标"),
		FADPlayerMovementMath::ShouldFaceLockOnTarget(true, false, true));
	TestFalse(TEXT("非锁定 Locomotion 不应进入锁敌朝向"),
		FADPlayerMovementMath::ShouldFaceLockOnTarget(false, false, false));

	TestTrue(TEXT("镜头 Yaw 0 时前输入沿世界 X"),
		FADPlayerMovementMath::BuildCameraRelativeWorldInput(FVector2D(0.0, 1.0), 0.0)
			.Equals(FVector(1.0, 0.0, 0.0), UE_DOUBLE_SMALL_NUMBER));
	TestTrue(TEXT("镜头 Yaw 90 时前输入沿世界 Y"),
		FADPlayerMovementMath::BuildCameraRelativeWorldInput(FVector2D(0.0, 1.0), 90.0)
			.Equals(FVector(0.0, 1.0, 0.0), UE_KINDA_SMALL_NUMBER));
	TestTrue(TEXT("镜头 Yaw 90 时右输入沿世界负 X"),
		FADPlayerMovementMath::BuildCameraRelativeWorldInput(FVector2D(1.0, 0.0), 90.0)
			.Equals(FVector(-1.0, 0.0, 0.0), UE_KINDA_SMALL_NUMBER));

	const FVector DiagonalInput = FADPlayerMovementMath::BuildCameraRelativeWorldInput(FVector2D(1.0, 1.0), 0.0);
	const FVector ConstrainedInput = FADPlayerMovementMath::ConstrainCloseRangeMove(
		DiagonalInput,
		FVector::ZeroVector,
		FVector(50.0, 0.0, 0.0),
		80.0,
		false);
	TestTrue(TEXT("贴身时只移除朝目标分量并保留横移"),
		ConstrainedInput.Equals(FVector(0.0, UE_INV_SQRT_2, 0.0), UE_KINDA_SMALL_NUMBER));
	TestTrue(TEXT("贴身时远离目标的输入保持不变"),
		FADPlayerMovementMath::ConstrainCloseRangeMove(
			FVector(-1.0, 0.0, 0.0), FVector::ZeroVector, FVector(50.0, 0.0, 0.0), 80.0, false)
			.Equals(FVector(-1.0, 0.0, 0.0), UE_DOUBLE_SMALL_NUMBER));
	TestTrue(TEXT("距离足够时朝目标输入保持不变"),
		FADPlayerMovementMath::ConstrainCloseRangeMove(
			FVector(1.0, 0.0, 0.0), FVector::ZeroVector, FVector(100.0, 0.0, 0.0), 80.0, false)
			.Equals(FVector(1.0, 0.0, 0.0), UE_DOUBLE_SMALL_NUMBER));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FADHitDetectionSamplingTest,
	"ActionDemo.Combat.HitDetectionSampling",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FADHitDetectionSamplingTest::RunTest(const FString& Parameters)
{
	auto* Profile = NewObject<UADHitDetectionProfile>();
	auto& Definition = Profile->Volumes.AddDefaulted_GetRef();
	Definition.Shape = EADHitVolumeShape::Box;
	FADResolvedHitShape Start, End;
	Start.HalfExtent = End.HalfExtent = FVector(60., 80., 0.);
	int32 Required = 0;
	auto Steps = [&] { return FADHitGeometry::CalculateSamplingSubsteps(Definition, Start, End, *Profile, Required); };
	TestEqual(TEXT("静止体积仍执行一次检测"), Steps(), 1);
	End.Transform.SetLocation(FVector(1200., 0., 0.));
	TestEqual(TEXT("纯平移由一次完整 Sweep 连续覆盖"), Steps(), 1);
	End.Transform.SetRotation(FQuat(FVector::UpVector, UE_DOUBLE_HALF_PI));
	TestEqual(TEXT("半径 100cm 的 90 度旋转仍需细分"), Steps(), 8);
	Start.HalfExtent = End.HalfExtent = FVector(100., 200., 200.);
	End.Transform.SetRotation(FQuat(FVector::UpVector, UE_DOUBLE_PI));
	TestEqual(TEXT("默认预算限制过大转角"), Steps(), 16);
	TestEqual(TEXT("特殊攻击半周转身需要 48 步"), Required, 48);
	Profile->MaxSubstepsPerFrame = 48;
	TestEqual(TEXT("高速配置保留旋转精度"), Steps(), 48);
	End.Transform.SetRotation(FQuat::Identity);
	End.HalfExtent.X += 90.;
	TestEqual(TEXT("双锚点盒子的尺寸变化也必须细分"), Steps(), 5);
	Profile->MaxSubstepsPerFrame = 999;
	End.HalfExtent.X += 10000.;
	TestEqual(TEXT("异常配置仍受硬上限约束"), Steps(), UADHitDetectionProfile::HardMaxSubsteps);
	Definition.Shape = EADHitVolumeShape::Sphere;
	Start.SphereRadius = End.SphereRadius = 150.f;
	End.Transform.SetRotation(FQuat(FVector::UpVector, UE_DOUBLE_PI));
	TestEqual(TEXT("球体自旋不改变碰撞覆盖"), Steps(), 1);

	// 球体有偏心量时，旋转挂点会改变中心轨迹。平移和缩放也应按各自的时刻插值。
	Definition.AnchorMode = EADHitAnchorMode::OwnerRootFollow;
	Definition.LocalTransform.SetTranslation(FVector(200., 0., 0.));
	auto Resolve = [&](const FTransform& Anchor, FADResolvedHitShape& Shape)
	{
		return FADHitGeometry::Resolve(Definition, Anchor, FTransform::Identity,
			[](FName, FTransform&) { return false; }, Shape);
	};
	TestTrue(TEXT("解析偏心球起点"), Resolve(FTransform::Identity, Start));
	TestTrue(TEXT("解析偏心球终点"), Resolve(FTransform(FRotator(0., 90., 0.), FVector(100., 0., 0.), FVector(2.)), End));
	TestTrue(TEXT("偏心球体保留弧线细分"), Steps() > 1);
	const auto Middle = FADHitGeometry::Interpolate(Start, End, .5f);
	const FVector Expected = FVector(50., 0., 0.) + FRotator(0., 45., 0.).Vector() * 300.;
	TestTrue(TEXT("挂点平移与偏心量旋转分开插值"), Middle.Transform.GetLocation().Equals(Expected, .01));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FADInitialOverlapContactTest,
	"ActionDemo.Combat.InitialOverlapContact",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FADInitialOverlapContactTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	auto* Source = World->SpawnActor<AADCharacterBase>();
	auto* Target = World->SpawnActor<AADCharacterBase>(FVector(160, 0, 0), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("攻击者"), Source) || !TestNotNull(TEXT("受击者"), Target)) return false;
	auto* SourceASC = Source->GetADAbilitySystemComponent();
	auto* TargetASC = Target->GetADAbilitySystemComponent();
	SourceASC->InitAbilityActorInfo(Source, Source);
	TargetASC->InitAbilityActorInfo(Target, Target);
	SourceASC->InitStats(UADBaseAttributeSet::StaticClass(), nullptr);
	TargetASC->InitStats(UADBaseAttributeSet::StaticClass(), nullptr);
	SourceASC->SetNumericAttributeBase(UADBaseAttributeSet::GetAttackPowerAttribute(), 10.f);
	TargetASC->SetNumericAttributeBase(UADBaseAttributeSet::GetMaxHealthAttribute(), 1000.f);
	TargetASC->SetNumericAttributeBase(UADBaseAttributeSet::GetHealthAttribute(), 1000.f);
	TargetASC->GiveAbility(FGameplayAbilitySpec(UADGameplayAbility_ReceiveHit::StaticClass(), 1));
	const auto* Capsule = Target->GetCapsuleComponent();
	const FVector Center = Capsule->GetComponentLocation();
	const float Radius = Capsule->GetScaledCapsuleRadius();
	FVector Point, Normal;
	FADHitGeometry::ResolveCapsuleContact(*Capsule, Center, Source->GetActorLocation(), Point, Normal);
	TestTrue(TEXT("中轴重叠取攻击者一侧表面"), Point.Equals(Center - FVector::ForwardVector * Radius, .01));
	FADHitGeometry::ResolveCapsuleContact(*Capsule, Center + FVector(0, 0, 200), Center, Point, Normal);
	TestTrue(TEXT("上方来袭取胶囊端盖"), Point.Equals(Center + FVector::UpVector * Capsule->GetScaledCapsuleHalfHeight(), .01));

	auto* Attack = GetMutableDefault<UADGameplayAbility_AttackBase>();
	auto* Original = Attack->ActionData.Get();
	ON_SCOPE_EXIT { Attack->ActionData = Original; };
	auto* Montage = NewObject<UAnimMontage>();
	Attack->ActionData = NewObject<UADCombatActionData>();
	Attack->ActionData->AttackMontage = Montage;
	Attack->ActionData->DamageEffectClass = UADGameplayEffect_Damage::StaticClass();
	auto* Profile = NewObject<UADHitDetectionProfile>();
	auto& Volume = Profile->Volumes.AddDefaulted_GetRef();
	Volume.AnchorMode = EADHitAnchorMode::OwnerRootFollow;
	Volume.Shape = EADHitVolumeShape::Box;
	Volume.LocalTransform.SetTranslation(Center - FVector(Radius + 8., 0, 0));
	Volume.BoxHalfExtent = FVector(18, 10, 10);
	// Chaos 可能直接给出与表现点相同的接触点，用相同参数独立查询，保留原始结果作对照。
	TArray<FHitResult> PhysicsHits;
	const FVector Start = Volume.LocalTransform.GetLocation();
	World->SweepMultiByChannel(PhysicsHits, Start, Start, FQuat::Identity, Profile->TraceChannel.GetValue(),
		FCollisionShape::MakeBox(Volume.BoxHalfExtent), FCollisionQueryParams(NAME_None, false, Source));
	const FHitResult* Reference = PhysicsHits.FindByPredicate([Capsule](const FHitResult& Hit)
	{
		return Hit.GetComponent() == Capsule;
	});
	if (!TestNotNull(TEXT("独立查询命中胶囊"), Reference)) return false;
	auto* Detection = Source->GetHitDetectionComponent();
	auto* Notify = NewObject<UADAnimNotifyState_HitDetection>();
	int32 Count = 0;
	FADCombatHitEventData Contact;
	TargetASC->GenericGameplayEventCallbacks.FindOrAdd(ADGameplayTags::Event_Hit_Confirm).AddLambda(
		[&](const FGameplayEventData* Event)
		{
			if (const auto* Payload = Cast<UADCombatHitEventPayload>(Event->OptionalObject2))
			{
				Contact = Payload->HitData;
				++Count;
			}
		});
	Source->GetCombatComponent()->NotifyActionStartedWithContext(ADGameplayTags::Ability_CommonAttack_1, Attack->GetClass());
	Detection->BeginHitWindow(12, NewObject<UAnimMontage>(), Profile, Source->GetMesh(), Notify);
	TestEqual(TEXT("迟到的其他攻击不得借用本次动作命中"), Count, 0);
	Detection->BeginHitWindow(13, Montage, Profile, Source->GetMesh(), Notify);
	Detection->BeginHitWindow(13, Montage, Profile, Source->GetMesh(), Notify);
	Detection->UpdateHitWindow(13, Montage, .016f);
	Detection->EndHitWindow(13, Montage);
	TestEqual(TEXT("真实 HitBox 起始重叠只提交一次"), Count, 1);
	TestTrue(TEXT("原始 Sweep 保留起始重叠"), Contact.HitResult.bStartPenetrating);
	TestTrue(TEXT("表现点在目标表面"), Contact.HitLocation.Equals(Center - FVector::ForwardVector * Radius, .1));
	TestTrue(TEXT("表现法线朝外"), Contact.HitNormal.Equals(-FVector::ForwardVector, .01));
	TestTrue(TEXT("保留原始物理接触点"), Contact.HitResult.ImpactPoint.Equals(Reference->ImpactPoint, .01));
	TestTrue(TEXT("保留原始物理法线"), Contact.HitResult.ImpactNormal.Equals(Reference->ImpactNormal, .01));
	TestEqual(TEXT("保留原始穿透深度"), Contact.HitResult.PenetrationDepth, Reference->PenetrationDepth);
	TestTrue(TEXT("起始重叠仍走正常扣血"), TargetASC->GetNumericAttribute(UADBaseAttributeSet::GetHealthAttribute()) < 1000.f);

	// 检测盒本身已越过墙，路径仍应检查攻击者与目标间的遮挡。
	auto* Wall = World->SpawnActor<AActor>();
	auto* Blocker = NewObject<UBoxComponent>(Wall);
	Wall->SetRootComponent(Blocker);
	Blocker->SetBoxExtent(FVector(5., 200., 200.));
	Blocker->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Blocker->SetCollisionResponseToAllChannels(ECR_Ignore);
	Blocker->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Blocker->RegisterComponent();
	Wall->SetActorLocation(Center * .5);
	Detection->BeginHitWindow(14, Montage, Profile, Source->GetMesh(), Notify);
	Detection->EndHitWindow(14, Montage);
	TestEqual(TEXT("隔墙时已越过障碍的判定盒不可穿墙命中"), Count, 1);
	Blocker->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// 细盒高速通过目标，起点和终点都不重叠，单次 Sweep 必须保留中途接触。
	Volume.LocalTransform.SetTranslation(FVector(-400., 0., 0.));
	Volume.BoxHalfExtent = FVector(2.);
	Detection->BeginHitWindow(15, Montage, Profile, Source->GetMesh(), Notify);
	Source->SetActorLocation(FVector(1200., 0., 0.));
	Detection->UpdateHitWindow(15, Montage, .016f);
	Detection->EndHitWindow(15, Montage);
	TestEqual(TEXT("高速平移中途不漏判"), Count, 2);
	TestFalse(TEXT("连续扫掠不误判为起始重叠"), Contact.HitResult.bStartPenetrating);
	TestTrue(TEXT("非起始重叠使用原生碰撞点"), Contact.HitLocation.Equals(Contact.HitResult.ImpactPoint, .01));

	// 目标在 X=160。旋转 ±66° 时，半径 400 的弦穿过目标而弧不相交，半径 160 则相反。
	Volume.Shape = EADHitVolumeShape::Sphere;
	Volume.SphereRadius = 5.f;
	auto SweepArc = [&](int32 ID, double Offset)
	{
		Volume.LocalTransform.SetTranslation(FVector(Offset, 0., 0.));
		Source->SetActorLocationAndRotation(FVector::ZeroVector, FRotator(0., -66., 0.));
		Detection->BeginHitWindow(ID, Montage, Profile, Source->GetMesh(), Notify);
		Source->SetActorRotation(FRotator(0., 66., 0.));
		Detection->UpdateHitWindow(ID, Montage, .033f);
		Detection->EndHitWindow(ID, Montage);
	};
	SweepArc(16, 400.);
	TestEqual(TEXT("不误伤弦线内侧目标"), Count, 2);
	SweepArc(17, 160.);
	TestEqual(TEXT("偏心体积转身扫过外缘目标"), Count, 3);

	// 细分弧线的多个子步会依次收集到同一个目标。首个接触回调重开同名窗口时，
	// 新窗口从当前末端姿态开始，不得再次消费旧弧线中部的接触。
	Profile->MaxPathError = 1.f;
	bool bReopened = false;
	auto Reopen = TargetASC->GenericGameplayEventCallbacks.FindOrAdd(ADGameplayTags::Event_Hit_Confirm).AddLambda(
		[&](const FGameplayEventData*)
		{
			if (bReopened) return;
			bReopened = true;
			Detection->EndHitWindow(18, Montage);
			Detection->BeginHitWindow(18, Montage, Profile, Source->GetMesh(), Notify);
		});
	SweepArc(18, 160.);
	TargetASC->GenericGameplayEventCallbacks.FindChecked(ADGameplayTags::Event_Hit_Confirm).Remove(Reopen);
	TestTrue(TEXT("同一动作内同步重开窗口"), bReopened);
	TestEqual(TEXT("重开窗口不应消费上一轮已经采集的接触"), Count, 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FADDamageFormulaBoundaryTest,
	"ActionDemo.Combat.DamageFormulaBoundary",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FADDamageFormulaBoundaryTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("基础公式应扣除防御"), UADDamageExecutionCalculation::CalculateDamage(100.0f, 25.0f, 1.0f), 75.0f);
	TestEqual(TEXT("倍率应先作用于攻击力"), UADDamageExecutionCalculation::CalculateDamage(100.0f, 25.0f, 0.5f), 25.0f);
	TestEqual(TEXT("防御超过缩放攻击力时仍保留最低伤害"), UADDamageExecutionCalculation::CalculateDamage(10.0f, 100.0f, 1.0f), 1.0f);
	TestEqual(TEXT("负防御按零处理"), UADDamageExecutionCalculation::CalculateDamage(10.0f, -20.0f, 1.0f), 10.0f);
	TestEqual(TEXT("零攻击力不产生伤害"), UADDamageExecutionCalculation::CalculateDamage(0.0f, 0.0f, 1.0f), 0.0f);
	TestEqual(TEXT("负攻击力不产生伤害"), UADDamageExecutionCalculation::CalculateDamage(-10.0f, 0.0f, 1.0f), 0.0f);
	TestEqual(TEXT("零倍率不产生伤害"), UADDamageExecutionCalculation::CalculateDamage(100.0f, 0.0f, 0.0f), 0.0f);
	TestEqual(TEXT("负倍率不产生伤害"), UADDamageExecutionCalculation::CalculateDamage(100.0f, 0.0f, -1.0f), 0.0f);

	FADDamageRequest DamageRequest;
	DamageRequest.AttackPower = 100.0f;
	DamageRequest.Defense = 25.0f;
	DamageRequest.DamageScale = 1.5f;
	const FADDamageResult DamageResult = UADDamageExecutionCalculation::EvaluateDamageRequest(DamageRequest);
	TestEqual(TEXT("请求结算应复用唯一公式边界"), DamageResult.FinalDamage, 125.0f);
	TestTrue(TEXT("正值结果应标记为可应用伤害"), DamageResult.bHasDamage);
	TestFalse(TEXT("纯公式结算不得伪造已应用状态"), DamageResult.bApplied);
	TestEqual(TEXT("结果应保留原始请求"), DamageResult.Request.AttackPower, 100.0f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FADMotionWarpingCollisionScopeTest,
	"ActionDemo.Combat.MotionWarpingCollisionScope",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FADMotionWarpingCollisionScopeTest::RunTest(const FString& Parameters)
{
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false);
	AADCharacterBase* Attacker = TestWorld->SpawnActor<AADCharacterBase>();
	AADEnemyCharacter* ExistingEnemy = TestWorld->SpawnActor<AADEnemyCharacter>();
	if (!TestNotNull(TEXT("碰撞作用域需要攻击者"), Attacker)
		|| !TestNotNull(TEXT("碰撞作用域需要已有敌人"), ExistingEnemy))
	{
		TestWorld->DestroyWorld(false);
		return false;
	}

	UADMotionWarpingCollisionScopeComponent* ScopeComponent = Attacker->GetMotionWarpingCollisionScopeComponent();
	URootMotionModifier_SkewWarp* FirstModifier = NewObject<URootMotionModifier_SkewWarp>(Attacker);
	URootMotionModifier_SkewWarp* SecondModifier = NewObject<URootMotionModifier_SkewWarp>(Attacker);
	if (!TestNotNull(TEXT("攻击者必须装配 MotionWarping 碰撞作用域"), ScopeComponent))
	{
		TestWorld->DestroyWorld(false);
		return false;
	}

	// 预先存在的忽略关系必须在所有窗口结束后仍保留。
	ExistingEnemy->GetCapsuleComponent()->IgnoreActorWhenMoving(Attacker, true);
	ScopeComponent->BeginWarpScope(FirstModifier, true);
	ScopeComponent->BeginWarpScope(SecondModifier, true);
	TArray<AActor*> AttackerIgnoredActors = Attacker->GetCapsuleComponent()->CopyArrayOfMoveIgnoreActors();
	TestTrue(TEXT("穿敌窗口应让攻击者忽略已有敌人"), AttackerIgnoredActors.Contains(ExistingEnemy));

	AADEnemyCharacter* SpawnedEnemy = TestWorld->SpawnActor<AADEnemyCharacter>();
	AttackerIgnoredActors = Attacker->GetCapsuleComponent()->CopyArrayOfMoveIgnoreActors();
	TestTrue(TEXT("窗口期间动态生成的敌人应加入忽略关系"), AttackerIgnoredActors.Contains(SpawnedEnemy));

	ScopeComponent->EndWarpScope(FirstModifier);
	AttackerIgnoredActors = Attacker->GetCapsuleComponent()->CopyArrayOfMoveIgnoreActors();
	TestTrue(TEXT("重叠窗口结束一个后仍必须保持忽略"), AttackerIgnoredActors.Contains(ExistingEnemy));
	ScopeComponent->EndWarpScope(SecondModifier);
	AttackerIgnoredActors = Attacker->GetCapsuleComponent()->CopyArrayOfMoveIgnoreActors();
	TestFalse(TEXT("所有窗口结束后应撤销本系统新增的攻击者忽略"), AttackerIgnoredActors.Contains(ExistingEnemy));
	TArray<AActor*> EnemyIgnoredActors = ExistingEnemy->GetCapsuleComponent()->CopyArrayOfMoveIgnoreActors();
	TestTrue(TEXT("敌人侧原有忽略关系必须保留"), EnemyIgnoredActors.Contains(Attacker));

	auto* Combat = Attacker->GetCombatComponent();
	const int32 FirstSerial = Combat->NotifyActionStartedWithContext(ADGameplayTags::Ability_CommonAttack_1, nullptr);
	ScopeComponent->BeginWarpScope(FirstModifier, true);
	Combat->NotifyActionEndedByContext(ADGameplayTags::Ability_CommonAttack_1, FirstSerial);
	TestFalse(TEXT("动作结束不等待位移通知才恢复碰撞"),
		Attacker->GetCapsuleComponent()->CopyArrayOfMoveIgnoreActors().Contains(ExistingEnemy));
	Combat->NotifyActionStartedWithContext(ADGameplayTags::Ability_CommonAttack_1, nullptr);
	ScopeComponent->BeginWarpScope(SecondModifier, true);
	ScopeComponent->EndWarpScope(FirstModifier);
	TestTrue(TEXT("迟到的位移结束不能解除下一动作的碰撞策略"),
		Attacker->GetCapsuleComponent()->CopyArrayOfMoveIgnoreActors().Contains(ExistingEnemy));
	Combat->ResetCombatState();
	TestFalse(TEXT("强制复位立即恢复碰撞"),
		Attacker->GetCapsuleComponent()->CopyArrayOfMoveIgnoreActors().Contains(ExistingEnemy));

	TestWorld->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FADPerfectDodgeRoutingTest,
	"ActionDemo.Combat.PerfectDodgeRouting",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FADPerfectDodgeRoutingTest::RunTest(const FString& Parameters)
{
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false);
	AADCharacterBase* Instigator = TestWorld->SpawnActor<AADCharacterBase>();
	AADCharacterBase* Target = TestWorld->SpawnActor<AADCharacterBase>();
	if (!TestNotNull(TEXT("完美闪避路由需要攻击方"), Instigator)
		|| !TestNotNull(TEXT("完美闪避路由需要目标"), Target))
	{
		TestWorld->DestroyWorld(false);
		return false;
	}

	UADAbilitySystemComponent* InstigatorASC = Instigator->GetADAbilitySystemComponent();
	UADAbilitySystemComponent* TargetASC = Target->GetADAbilitySystemComponent();
	InstigatorASC->InitAbilityActorInfo(Instigator, Instigator);
	TargetASC->InitAbilityActorInfo(Target, Target);
	InstigatorASC->InitStats(UADBaseAttributeSet::StaticClass(), nullptr);
	TargetASC->InitStats(UADBaseAttributeSet::StaticClass(), nullptr);
	InstigatorASC->SetNumericAttributeBase(UADBaseAttributeSet::GetAttackPowerAttribute(), 100.0f);
	TargetASC->SetNumericAttributeBase(UADBaseAttributeSet::GetMaxHealthAttribute(), 100.0f);
	TargetASC->SetNumericAttributeBase(UADBaseAttributeSet::GetHealthAttribute(), 100.0f);
	TargetASC->SetNumericAttributeBase(UADBaseAttributeSet::GetDefenseAttribute(), 0.0f);
	TargetASC->GiveAbility(FGameplayAbilitySpec(UADGameplayAbility_ReceiveHit::StaticClass(), 1));

	int32 PerfectEventCount = 0;
	TargetASC->GenericGameplayEventCallbacks.FindOrAdd(ADGameplayTags::Event_Defense_PerfectDodge)
		.AddLambda([&PerfectEventCount](const FGameplayEventData* EventData)
		{
			if (EventData != nullptr)
			{
				++PerfectEventCount;
			}
		});

	FADCombatHitEventData HitData;
	HitData.InstigatorCharacter = Instigator;
	HitData.TargetCharacter = Target;
	HitData.SourceActionTag = ADGameplayTags::Ability_CommonAttack_1;
	HitData.SourceActionSerial = 1;
	HitData.HitEventTag = ADGameplayTags::Event_Hit_Confirm;
	HitData.DamageEffectClass = UADGameplayEffect_Damage::StaticClass();
	HitData.DamageScale = 1.0f;

	const float InitialHealth = TargetASC->GetNumericAttribute(UADBaseAttributeSet::GetHealthAttribute());
	TargetASC->AddLooseGameplayTag(ADGameplayTags::State_Dodge_Perfect);
	Instigator->GetCombatComponent()->HandleHitConfirmed(HitData);
	TestEqual(TEXT("旧 Perfect 标签不再触发完美闪避"), PerfectEventCount, 0);
	TestEqual(
		TEXT("仅旧 Perfect 标签不能抵消真实命中"),
		TargetASC->GetNumericAttribute(UADBaseAttributeSet::GetHealthAttribute()),
		0.0f);

	TargetASC->RemoveLooseGameplayTag(ADGameplayTags::State_Dodge_Perfect);
	Instigator->GetCombatComponent()->HandleHitConfirmed(HitData);
	TestEqual(TEXT("窗口外普通命中不得追加完美闪避事件"), PerfectEventCount, 0);
	TestTrue(
		TEXT("窗口外普通命中应进入 ReceiveHit 并扣除 Health"),
		TargetASC->GetNumericAttribute(UADBaseAttributeSet::GetHealthAttribute()) < InitialHealth);

	TestWorld->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FADActionSerialTest,
	"ActionDemo.Combat.ActionSerial",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FADActionSerialTest::RunTest(const FString& Parameters)
{
	UADCombatComponent* Combat = NewObject<UADCombatComponent>();
	AADCharacterBase* AttackTarget = NewObject<AADCharacterBase>();
	const FGameplayTag ActionTag = ADGameplayTags::Ability_CommonAttack_1;
	const FGameplayTag OtherActionTag = ADGameplayTags::Ability_CommonAttack_2;

	const int32 Serial1 = Combat->NotifyActionStartedWithContext(
		ActionTag,
		UADGameplayAbility_AttackBase::StaticClass(),
		AttackTarget);
	TestTrue(TEXT("动作开始后应存在活跃动作"), Combat->HasActiveAction());
	TestEqual(TEXT("攻击目标应随动作上下文冻结"), Combat->GetCurrentActionTargetCharacter(), AttackTarget);

	// 过期/错误 Serial 的结束通知必须被忽略
	Combat->NotifyActionEndedByContext(ActionTag, Serial1 + 999);
	TestTrue(TEXT("错误 Serial 的结束通知不得结束当前动作"), Combat->HasActiveAction());

	// 错误 ActionTag 的结束通知必须被忽略
	Combat->NotifyActionEndedByContext(OtherActionTag, Serial1);
	TestTrue(TEXT("错误 ActionTag 的结束通知不得结束当前动作"), Combat->HasActiveAction());

	// 正确上下文才能结束
	Combat->NotifyActionEndedByContext(ActionTag, Serial1);
	TestFalse(TEXT("正确上下文的结束通知应结束动作"), Combat->HasActiveAction());
	TestNull(TEXT("动作结束后必须清空攻击目标，不能泄漏到后续攻击"), Combat->GetCurrentActionTargetCharacter());
	const FADCombatSnapshot CompletedSnapshot = Combat->GetCombatSnapshot();
	TestTrue(TEXT("结束后快照应记录最近完成动作"), CompletedSnapshot.LastCompletedActionTag.MatchesTagExact(ActionTag));
	TestTrue(TEXT("快照应匹配最近完成的动作上下文"), CompletedSnapshot.MatchesLastCompletedAction(ActionTag, Serial1));

	// 新动作 Serial 必须递增；旧 Serial 迟到回调不得污染新动作
	const int32 Serial2 = Combat->NotifyActionStartedWithContext(ActionTag, UADGameplayAbility_AttackBase::StaticClass());
	TestTrue(TEXT("新动作 Serial 应大于旧 Serial"), Serial2 > Serial1);
	Combat->NotifyActionEndedByContext(ActionTag, Serial1);
	TestTrue(TEXT("旧 Serial 的迟到结束通知不得结束新动作"), Combat->HasActiveAction());

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FADCancelWindowAnimIsolationTest,
	"ActionDemo.Combat.CancelWindowAnimIsolation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FADCancelWindowAnimIsolationTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	AADCharacterBase* Owner = World->SpawnActor<AADCharacterBase>();
	if (!TestNotNull(TEXT("测试角色"), Owner)) return false;
	UADCombatComponent* Combat = Owner->GetCombatComponent();
	UADAbilitySystemComponent* ASC = Owner->GetADAbilitySystemComponent();
	UAnimMontage* MontageA = NewObject<UAnimMontage>();
	UAnimMontage* MontageB = NewObject<UAnimMontage>();
	const FGameplayTag ComboWindow = ADGameplayTags::Window_Combo;
	const FGameplayTag ActionCancelWindow = ADGameplayTags::Window_Cancel_Action;
	auto* Attack = GetMutableDefault<UADGameplayAbility_AttackBase>();
	UADCombatActionData* Original = Attack->ActionData;
	ON_SCOPE_EXIT { Attack->ActionData = Original; };
	Attack->ActionData = NewObject<UADCombatActionData>();
	Attack->ActionData->AttackMontage = MontageA;

	Combat->BeginComboWindowFromNotify(MontageA, 99);
	TestFalse(TEXT("动作开始前的通知无效"), Combat->IsCancelWindowActive(ComboWindow));
	Combat->NotifyActionStartedWithContext(ADGameplayTags::Ability_CommonAttack_1, Attack->GetClass());
	Combat->BeginComboWindowFromNotify(MontageB, 99);
	Combat->BeginActionCancelWindowFromNotify(nullptr, 99);
	Combat->BeginActionCancelWindowFromNotify(MontageA, INDEX_NONE);
	TestTrue(TEXT("来源或 ID 无效的 Begin 不能开窗"), Combat->GetCombatSnapshot().ActiveCancelWindowTags.IsEmpty());

	// 被打断旧 Montage 的迟到 NotifyEnd 不得关闭当前动画开启的窗口
	Combat->BeginComboWindowFromNotify(MontageA, 100);
	TestTrue(TEXT("窗口开启后应为激活状态"), Combat->IsCancelWindowActive(ComboWindow));
	Combat->EndComboWindowFromNotify(MontageB, 100);
	TestTrue(TEXT("来自其他动画的 NotifyEnd 不得关闭窗口"), Combat->IsCancelWindowActive(ComboWindow));
	Combat->EndComboWindowFromNotify(MontageA, 100);
	TestFalse(TEXT("来源动画自己的 NotifyEnd 应关闭窗口"), Combat->IsCancelWindowActive(ComboWindow));

	// 同一动画的重叠 NotifyInstance 必须独立关闭。
	Combat->BeginComboWindowFromNotify(MontageA, 101);
	Combat->BeginComboWindowFromNotify(MontageA, 102);
	Combat->BeginComboWindowFromNotify(MontageA, 102);
	Combat->BeginActionCancelWindowFromNotify(MontageA, 103);
	Combat->BeginCancelWindowByTag(ActionCancelWindow);
	Combat->BeginCancelWindowByTag(ActionCancelWindow);
	Combat->EndCancelWindowByTag(ActionCancelWindow);
	Combat->EndActionCancelWindowFromNotify(MontageA, 103);
	TestEqual(TEXT("另一种窗口和重复 Begin 不增加连段计数"), ASC->GetTagCount(ComboWindow), 1);
	TestEqual(TEXT("混合来源只持有一份动作取消标签"), ASC->GetTagCount(ActionCancelWindow), 1);
	Combat->EndComboWindowFromNotify(MontageA, 101);
	TestTrue(TEXT("重叠窗口只结束一层时应保持激活"), Combat->IsCancelWindowActive(ComboWindow));
	Combat->EndComboWindowFromNotify(MontageA, 102);
	TestFalse(TEXT("重叠窗口全部结束后应关闭"), Combat->IsCancelWindowActive(ComboWindow));

	TestEqual(TEXT("所有连段实例关闭后 ASC 同步归零"), ASC->GetTagCount(ComboWindow), 0);
	TestTrue(TEXT("手工取消窗口独立存在"), Combat->GetCombatSnapshot().bInActionCancelWindow);
	Combat->EndCancelWindowByTag(ActionCancelWindow);
	TestEqual(TEXT("最后一个手工来源关闭后 ASC 同步归零"), ASC->GetTagCount(ActionCancelWindow), 0);

	// 同 Montage 连续动作必须按 ActionSerial + NotifyInstance 隔离，旧 End 不得关闭新窗口。
	Combat->NotifyActionStartedWithContext(ADGameplayTags::Ability_CommonAttack_1, UADGameplayAbility_AttackBase::StaticClass());
	const int32 OldSerial = Combat->GetCombatSnapshot().CurrentActionSerial;
	Combat->RegisterActionMontageInstance(OldSerial, 44);
	TestTrue(TEXT("动作持有自己的完成通知身份"), Combat->IsCurrentActionPlayback(MontageA, 44));
	TestFalse(TEXT("不能替换完成通知的动画来源"), Combat->IsCurrentActionPlayback(MontageB, 44));
	Combat->BeginComboWindowFromNotify(MontageA, 200);
	Combat->NotifyActionStartedWithContext(ADGameplayTags::Ability_CommonAttack_2, UADGameplayAbility_AttackBase::StaticClass());
	Combat->RegisterActionMontageInstance(Combat->GetCombatSnapshot().CurrentActionSerial, 45);
	Combat->RegisterActionMontageInstance(OldSerial, 44);
	TestFalse(TEXT("旧实例不能结束同资产新动作"), Combat->IsCurrentActionPlayback(MontageA, 44));
	TestTrue(TEXT("新动作仍持有完成通知身份"), Combat->IsCurrentActionPlayback(MontageA, 45));
	Combat->BeginComboWindowFromNotify(MontageA, 201);
	Combat->EndComboWindowFromNotify(MontageA, 200);
	TestTrue(TEXT("旧动作迟到 NotifyEnd 不得关闭新动作窗口"), Combat->IsCancelWindowActive(ComboWindow));
	Combat->EndComboWindowFromNotify(MontageA, 201);
	TestFalse(TEXT("新动作自己的 NotifyEnd 应关闭窗口"), Combat->IsCancelWindowActive(ComboWindow));

	TestEqual(TEXT("换动作清理旧引用，无残留标签"), ASC->GetTagCount(ComboWindow), 0);
	ASC->AddLooseGameplayTag(ComboWindow);
	Combat->BeginComboWindowFromNotify(MontageA, 202);
	Combat->BeginActionCancelWindowFromNotify(MontageA, 203);
	TestEqual(TEXT("外部持有的计数独立"), ASC->GetTagCount(ComboWindow), 2);
	Combat->ResetCancelWindowState();
	Combat->ResetCancelWindowState();
	Combat->EndComboWindowFromNotify(MontageA, 202);
	TestEqual(TEXT("重复重置和迟到 End 不可扣除其他来源"), ASC->GetTagCount(ComboWindow), 1);
	TestEqual(TEXT("重置清理本组件动作取消标签"), ASC->GetTagCount(ActionCancelWindow), 0);
	ASC->RemoveLooseGameplayTag(ComboWindow);

	// 蓝图通用入口（无动画来源）与动画来源互不干扰
	Combat->BeginCancelWindowByTag(ActionCancelWindow);
	Combat->EndActionCancelWindowFromNotify(MontageA, 300);
	TestTrue(TEXT("动画来源的 End 不得关闭无来源开启的窗口"), Combat->IsCancelWindowActive(ActionCancelWindow));
	Combat->EndCancelWindowByTag(ActionCancelWindow);
	TestFalse(TEXT("无来源 End 应关闭无来源开启的窗口"), Combat->IsCancelWindowActive(ActionCancelWindow));
	Combat->BeginComboWindowFromNotify(MontageA, 301);
	Combat->ResetCombatState();
	Combat->BeginComboWindowFromNotify(MontageA, 302);
	TestEqual(TEXT("强制中断后不接受迟到 Begin"), ASC->GetTagCount(ComboWindow), 0);

	const FGameplayTag Tag = ADGameplayTags::Ability_CommonAttack_1;
	const int32 Replaced = Combat->NotifyActionStartedWithContext(Tag, UADGameplayAbility_AttackBase::StaticClass());
	int32 StartedInCallback = INDEX_NONE;
	int32 EndCount = 0;
	const auto Handle = Combat->OnCombatActionEnded.AddLambda([&](FGameplayTag EndedTag, int32 EndedSerial)
	{
		++EndCount;
		if (EndedSerial == Replaced)
		{
			TestFalse(TEXT("广播结束前已释放旧动作"), Combat->HasActiveAction());
			StartedInCallback = Combat->NotifyActionStartedWithContext(Tag, UADGameplayAbility_AttackBase::StaticClass());
			Combat->BeginComboWindowFromNotify(MontageA, 303);
		}
	});
	TestEqual(TEXT("替换期间启动了更新动作，外层不能再次覆盖"), Combat->NotifyActionStartedWithContext(
		ADGameplayTags::Ability_CommonAttack_2, UADGameplayAbility_AttackBase::StaticClass()), INDEX_NONE);
	Combat->NotifyActionEndedByContext(Tag, Replaced);
	TestTrue(TEXT("迟到结束不影响回调中启动的动作"), Combat->IsCurrentActionContext(Tag, StartedInCallback));
	TestEqual(TEXT("新动作窗口仍在"), ASC->GetTagCount(ComboWindow), 1);
	Combat->NotifyActionEndedByContext(Tag, StartedInCallback);
	Combat->ResetCombatState();
	Combat->OnCombatActionEnded.Remove(Handle);
	TestEqual(TEXT("每段只结束一次"), EndCount, 2);
	TestEqual(TEXT("回调中新开的最后一层也回收"), ASC->GetTagCount(ComboWindow), 0);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FADCancelRuleMatrixTest,
	"ActionDemo.Combat.CancelRuleMatrix",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FADCancelRuleMatrixTest::RunTest(const FString& Parameters)
{
	UADCombatComponent* Combat = NewObject<UADCombatComponent>();

	// 通过 CDO 注入测试用 ActionData；结束时恢复，避免污染其他测试
	UADGameplayAbility_AttackBase* AttackCDO = GetMutableDefault<UADGameplayAbility_AttackBase>();
	UADCombatActionData* SavedActionData = AttackCDO->ActionData;
	ON_SCOPE_EXIT
	{
		AttackCDO->ActionData = SavedActionData;
	};

	UADCombatActionData* TestActionData = NewObject<UADCombatActionData>();
	FADCombatCancelRule DodgeRule;
	DodgeRule.InputTag = ADGameplayTags::Input_Dodge;
	DodgeRule.bRequiresWindow = true;
	DodgeRule.RequiredWindowTag = ADGameplayTags::Window_Cancel_Action;
	DodgeRule.bAllowHighPriorityBypassWindow = true;
	TestActionData->CancelRules.Add(DodgeRule);
	AttackCDO->ActionData = TestActionData;

	// 无活跃动作：放行（FailureReason 仅为诊断标注）
	{
		FADCombatCancelRequest Request;
		Request.InputTag = ADGameplayTags::Input_Dodge;
		const FADCombatCancelDecision Decision = Combat->EvaluateCancelRequest(Request);
		TestTrue(TEXT("无活跃动作时应放行"), Decision.bCanActivateTarget);
		TestFalse(TEXT("无活跃动作时不应要求取消"), Decision.bShouldCancelCurrentAction);
	}

	Combat->NotifyActionStartedWithContext(ADGameplayTags::Ability_CommonAttack_1, UADGameplayAbility_AttackBase::StaticClass());

	// 规则匹配但窗口未开：拒绝，失败原因 WindowNotOpen
	{
		FADCombatCancelRequest Request;
		Request.InputTag = ADGameplayTags::Input_Dodge;
		const FADCombatCancelDecision Decision = Combat->EvaluateCancelRequest(Request);
		TestFalse(TEXT("窗口未开时应拒绝"), Decision.bCanActivateTarget);
		TestEqual(TEXT("失败原因应为 WindowNotOpen"), Decision.FailureReason, EADCancelFailureReason::WindowNotOpen);
	}

	// 高优先级绕过窗口
	{
		FADCombatCancelRequest Request;
		Request.InputTag = ADGameplayTags::Input_Dodge;
		Request.bHighPriority = true;
		const FADCombatCancelDecision Decision = Combat->EvaluateCancelRequest(Request);
		TestTrue(TEXT("高优先级应可绕过窗口"), Decision.bCanActivateTarget);
		TestTrue(TEXT("绕过窗口时应取消当前动作"), Decision.bShouldCancelCurrentAction);
	}

	// 窗口开启后普通请求放行
	{
		Combat->BeginCancelWindowByTag(ADGameplayTags::Window_Cancel_Action);
		FADCombatCancelRequest Request;
		Request.InputTag = ADGameplayTags::Input_Dodge;
		const FADCombatCancelDecision Decision = Combat->EvaluateCancelRequest(Request);
		TestTrue(TEXT("窗口开启后应放行"), Decision.bCanActivateTarget);
		Combat->EndCancelWindowByTag(ADGameplayTags::Window_Cancel_Action);
	}

	// 输入不匹配任何规则：NoMatchingRule
	{
		FADCombatCancelRequest Request;
		Request.InputTag = ADGameplayTags::Input_Attack_Light;
		const FADCombatCancelDecision Decision = Combat->EvaluateCancelRequest(Request);
		TestFalse(TEXT("不匹配的输入应拒绝"), Decision.bCanActivateTarget);
		TestEqual(TEXT("失败原因应为 NoMatchingRule"), Decision.FailureReason, EADCancelFailureReason::NoMatchingRule);
	}

	// 没有任何匹配字段的规则是数据配置错误：当前实现按不匹配处理（资产校验器负责拦截该配置）
	{
		UADCombatActionData* EmptyRuleData = NewObject<UADCombatActionData>();
		EmptyRuleData->CancelRules.AddDefaulted();
		AttackCDO->ActionData = EmptyRuleData;

		FADCombatCancelRequest Request;
		Request.InputTag = ADGameplayTags::Input_Dodge;
		const FADCombatCancelDecision Decision = Combat->EvaluateCancelRequest(Request);
		TestFalse(TEXT("空匹配字段规则不得放行任何输入"), Decision.bCanActivateTarget);
		TestEqual(TEXT("失败原因应为 NoMatchingRule"), Decision.FailureReason, EADCancelFailureReason::NoMatchingRule);
		AttackCDO->ActionData = TestActionData;
	}

	// 时间范围之外：OutsideActionTimeRange（无世界时 ElapsedTime 恒为 0）
	{
		UADCombatActionData* TimedRuleData = NewObject<UADCombatActionData>();
		FADCombatCancelRule TimedRule;
		TimedRule.InputTag = ADGameplayTags::Input_Dodge;
		TimedRule.bRequiresWindow = false;
		TimedRule.MinActionElapsedTime = 100.0f;
		TimedRuleData->CancelRules.Add(TimedRule);
		AttackCDO->ActionData = TimedRuleData;

		FADCombatCancelRequest Request;
		Request.InputTag = ADGameplayTags::Input_Dodge;
		const FADCombatCancelDecision Decision = Combat->EvaluateCancelRequest(Request);
		TestFalse(TEXT("时间范围外应拒绝"), Decision.bCanActivateTarget);
		TestEqual(TEXT("失败原因应为 OutsideActionTimeRange"), Decision.FailureReason, EADCancelFailureReason::OutsideActionTimeRange);
		AttackCDO->ActionData = TestActionData;
	}

	// 硬中断跳过所有规则
	{
		FADCombatCancelRequest Request;
		Request.bForceCancel = true;
		const FADCombatCancelDecision Decision = Combat->EvaluateCancelRequest(Request);
		TestTrue(TEXT("硬中断应无条件放行"), Decision.bCanActivateTarget);
		TestTrue(TEXT("硬中断应取消当前动作"), Decision.bShouldCancelCurrentAction);
	}

	// 机制条件不满足时必须给出独立原因，不能伪装成窗口未开。
	{
		FADCombatCancelEvaluationSnapshot EvaluationSnapshot;
		EvaluationSnapshot.CombatSnapshot = Combat->GetCombatSnapshot();
		EvaluationSnapshot.bHasCurrentActionData = true;
		FADCombatCancelRuleEvaluation& RuleEvaluation = EvaluationSnapshot.CancelRules.AddDefaulted_GetRef();
		RuleEvaluation.Rule = DodgeRule;
		RuleEvaluation.Rule.bRequiresWindow = false;
		RuleEvaluation.bOwnerConditionsSatisfied = false;

		FADCombatCancelRequest Request;
		Request.InputTag = ADGameplayTags::Input_Dodge;
		const FADCombatCancelDecision Decision = FADCombatCancelResolver::Evaluate(EvaluationSnapshot, Request);
		TestFalse(TEXT("机制条件不满足时应拒绝取消"), Decision.bCanActivateTarget);
		TestEqual(TEXT("失败原因应为 MechanicConditionsNotMet"), Decision.FailureReason,
			EADCancelFailureReason::MechanicConditionsNotMet);
	}

	// R7 解析器直接接受不可变快照；组件入口必须与同一解析器给出相同结果。
	{
		FADCombatCancelEvaluationSnapshot EvaluationSnapshot;
		EvaluationSnapshot.CombatSnapshot = Combat->GetCombatSnapshot();
		EvaluationSnapshot.bHasCurrentActionData = true;
		for (const FADCombatCancelRule& Rule : TestActionData->CancelRules)
		{
			FADCombatCancelRuleEvaluation& RuleEvaluation = EvaluationSnapshot.CancelRules.AddDefaulted_GetRef();
			RuleEvaluation.Rule = Rule;
		}

		FADCombatCancelRequest Request;
		Request.InputTag = ADGameplayTags::Input_Dodge;
		Request.bHighPriority = true;
		const FADCombatCancelDecision ResolverDecision = FADCombatCancelResolver::Evaluate(EvaluationSnapshot, Request);
		const FADCombatCancelDecision ComponentDecision = Combat->EvaluateCancelRequest(Request);
		TestEqual(TEXT("无状态解析器与组件入口应给出相同许可结果"), ResolverDecision.bCanActivateTarget, ComponentDecision.bCanActivateTarget);
		TestEqual(TEXT("无状态解析器与组件入口应给出相同取消结果"), ResolverDecision.bShouldCancelCurrentAction, ComponentDecision.bShouldCancelCurrentAction);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FADAbilityQueueBufferTest,
	"ActionDemo.Input.AbilityQueueBuffer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FADAbilityQueueBufferTest::RunTest(const FString& Parameters)
{
	UADAbilityQueueComponent* Queue = NewObject<UADAbilityQueueComponent>();
	Queue->BufferedInputLifetime = 0.35;

	const FADBufferedInputSnapshot First = Queue->BufferInputTag(ADGameplayTags::Input_Dodge, true, 10.0);
	FADBufferedInputSnapshot Peeked;
	TestTrue(TEXT("有效期内应能读取快照"), Queue->PeekFreshBufferedInput(Peeked, 10.35));
	TestTrue(TEXT("快照应记录高优先级"), Peeked.bHighPriority);
	TestEqual(TEXT("读取 Revision 应与写入一致"), Peeked.Revision, First.Revision);
	TestFalse(TEXT("超过真实时间有效期后不得读取"), Queue->PeekFreshBufferedInput(Peeked, 10.3501));

	// 后写覆盖前写，旧 Revision 不得清除新意图。
	const FADBufferedInputSnapshot Second = Queue->BufferInputTag(ADGameplayTags::Input_Attack_Light, false, 11.0);
	TestTrue(TEXT("覆盖应生成更大的 Revision"), Second.Revision > First.Revision);
	TestFalse(TEXT("旧 Revision 不得消费新意图"), Queue->ConsumeBufferedInputIfRevisionMatches(First));
	TestTrue(TEXT("旧 Revision 消费失败后新意图仍存在"), Queue->PeekFreshBufferedInput(Peeked, 11.1));
	TestTrue(TEXT("保留的应为新输入"), Peeked.InputTag.MatchesTagExact(ADGameplayTags::Input_Attack_Light));
	TestTrue(TEXT("匹配 Revision 应消费成功"), Queue->ConsumeBufferedInputIfRevisionMatches(Second));
	TestFalse(TEXT("消费后不应再有缓存"), Queue->HasBufferedInput());

	// Lifetime=0 保持兼容语义：不过期。
	Queue->BufferedInputLifetime = 0.0;
	const FADBufferedInputSnapshot Infinite = Queue->BufferInputTag(ADGameplayTags::Input_Attack_Light, false, 20.0);
	TestTrue(TEXT("零有效期配置应表示不过期"), Queue->PeekFreshBufferedInput(Peeked, 2000.0));
	TestTrue(TEXT("不过期快照仍可精确消费"), Queue->ConsumeBufferedInputIfRevisionMatches(Infinite));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FADAerialCombatStateTransitionTest,
	"ActionDemo.Combat.Aerial.StateTransition",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FADAerialCombatStateTransitionTest::RunTest(const FString& Parameters)
{
	FADAerialCombatStateMachine AerialCombat;
	const FGameplayTag ComboFamily = ADGameplayTags::Ability_CommonAttack_1;
	const FGameplayTag OtherFamily = ADGameplayTags::Ability_CommonAttack_2;

	TestEqual(TEXT("StartOnly 在地面应解析为起手"),
		AerialCombat.ResolveEntry(EADAerialEntryPolicy::StartOnly, ComboFamily), EADAerialResolvedEntry::Start);
	TestEqual(TEXT("ContinueOnly 在地面必须拒绝"),
		AerialCombat.ResolveEntry(EADAerialEntryPolicy::ContinueOnly, ComboFamily), EADAerialResolvedEntry::Denied);
	TestEqual(TEXT("StartOrContinue 在地面应解析为起手"),
		AerialCombat.ResolveEntry(EADAerialEntryPolicy::StartOrContinue, ComboFamily), EADAerialResolvedEntry::Start);

	const int32 CycleSerial = AerialCombat.OpenAirborneOpportunity();
	TestTrue(TEXT("打开空中机会应递增周期 Serial"), CycleSerial > 0);
	TestEqual(TEXT("新周期应进入 Eligible"), AerialCombat.GetSnapshot().Phase, EADAerialCombatPhase::Eligible);

	constexpr int32 FirstActionSerial = 10;
	TestTrue(TEXT("首段应消耗本次空中机会"),
		AerialCombat.BeginAction(EADAerialResolvedEntry::Start, ComboFamily, FirstActionSerial));
	TestTrue(TEXT("首段后应记录已消费标记"), AerialCombat.GetSnapshot().bComboConsumed);
	TestTrue(TEXT("首段后应定下连段族"), AerialCombat.GetSnapshot().MatchesComboFamily(ComboFamily));
	TestEqual(TEXT("StartOnly 在活跃周期不得重复起手"),
		AerialCombat.ResolveEntry(EADAerialEntryPolicy::StartOnly, ComboFamily), EADAerialResolvedEntry::Denied);
	TestEqual(TEXT("不同连段族不得续段"),
		AerialCombat.ResolveEntry(EADAerialEntryPolicy::ContinueOnly, OtherFamily), EADAerialResolvedEntry::Denied);
	TestEqual(TEXT("同族 ContinueOnly 应解析为续段"),
		AerialCombat.ResolveEntry(EADAerialEntryPolicy::ContinueOnly, ComboFamily), EADAerialResolvedEntry::Continue);
	TestEqual(TEXT("StartOrContinue 在活跃周期必须优先续段"),
		AerialCombat.ResolveEntry(EADAerialEntryPolicy::StartOrContinue, ComboFamily), EADAerialResolvedEntry::Continue);

	TestTrue(TEXT("取消旧动作前应建立 Handoff"),
		AerialCombat.PrepareHandoff(FirstActionSerial, ComboFamily));
	TestTrue(TEXT("旧动作结束不得锁死已准备的交接"), AerialCombat.EndAction(FirstActionSerial));
	constexpr int32 SecondActionSerial = 11;
	TestTrue(TEXT("新动作应领取 Handoff"),
		AerialCombat.BeginAction(EADAerialResolvedEntry::Continue, ComboFamily, SecondActionSerial));
	TestFalse(TEXT("过期 Cycle Serial 不得触发下降"), AerialCombat.BeginDescent(CycleSerial - 1, SecondActionSerial));
	TestFalse(TEXT("过期 Action Serial 不得触发下降"), AerialCombat.BeginDescent(CycleSerial, FirstActionSerial));
	TestTrue(TEXT("当前双 Serial 可以进入下降"), AerialCombat.BeginDescent(CycleSerial, SecondActionSerial));
	TestTrue(TEXT("下降阶段应保持根运动控制"), AerialCombat.GetSnapshot().IsAerialMovementActive());
	TestEqual(TEXT("下降阶段禁止继续空中动作"),
		AerialCombat.ResolveEntry(EADAerialEntryPolicy::StartOrContinue, ComboFamily), EADAerialResolvedEntry::Denied);
	TestTrue(TEXT("下降动作结束后应锁定到落地"), AerialCombat.EndAction(SecondActionSerial));
	TestEqual(TEXT("断连后应锁定"), AerialCombat.GetSnapshot().Phase, EADAerialCombatPhase::LockedUntilLanding);

	AerialCombat.Land();
	TestEqual(TEXT("落地后回到 Grounded"), AerialCombat.GetSnapshot().Phase, EADAerialCombatPhase::Grounded);
	TestFalse(TEXT("落地后清空已消费标记"), AerialCombat.GetSnapshot().bComboConsumed);
	const int32 ResetSerial = AerialCombat.ResetComboUsage();
	TestTrue(TEXT("显式重置应递增 Cycle Serial"), ResetSerial > CycleSerial);
	TestEqual(TEXT("显式重置后重新 Eligible"), AerialCombat.GetSnapshot().Phase, EADAerialCombatPhase::Eligible);

	FADAerialCombatStateMachine FailedHandoffCombat;
	const int32 FailedHandoffCycle = FailedHandoffCombat.OpenAirborneOpportunity();
	TestTrue(TEXT("失败交接场景首段应开始"),
		FailedHandoffCombat.BeginAction(EADAerialResolvedEntry::Start, ComboFamily, FirstActionSerial));
	TestTrue(TEXT("失败交接场景应准备 Handoff"),
		FailedHandoffCombat.PrepareHandoff(FirstActionSerial, ComboFamily));
	TestTrue(TEXT("旧动作结束后仍可识别失败交接"), FailedHandoffCombat.EndAction(FirstActionSerial));
	TestTrue(TEXT("目标激活失败应回滚到下坠"), FailedHandoffCombat.AbortHandoff(FirstActionSerial));
	TestEqual(TEXT("失败交接必须处于 Descending"), FailedHandoffCombat.GetSnapshot().Phase, EADAerialCombatPhase::Descending);
	TestFalse(TEXT("失败交接后旧回调不得改变状态"),
		FailedHandoffCombat.BeginDescent(FailedHandoffCycle, FirstActionSerial));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FADEnemyHitReactionProtocolTest,
	"ActionDemo.Combat.EnemyHitReaction.Protocol",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FADEnemyHitReactionProtocolTest::RunTest(const FString& Parameters)
{
	UADEnemyHitReactionComponent* Component = NewObject<UADEnemyHitReactionComponent>();
	UADEnemyHitReactionConfigData* Config = NewObject<UADEnemyHitReactionConfigData>(Component);
	Component->Configure(Config);
	TestEqual(TEXT("默认地面倒地阈值"), Config->GroundHitsToKnockDown, 3);
	TestEqual(TEXT("默认地面计数窗口"), Config->GroundHitCountWindow, 1.5f);
	TestEqual(TEXT("默认上挑上升时间"), Config->AirLaunchRiseDuration, 0.25f);
	TestEqual(TEXT("默认空中滞空时间"), Config->AirHitHoldDuration, 0.35f);
	TestEqual(TEXT("默认落地等待"), Config->AirLandedGetUpDelay, 1.2f);
	TestEqual(TEXT("默认地面倒地等待"), Config->GroundDownDuration, 1.2f);
	TestEqual(TEXT("空中 Hold Section"), Config->AirHoldSection, FName(TEXT("AirHold")));
	TestEqual(TEXT("空中落地复用 LandingDown Section"), Config->LandingDownSection, FName(TEXT("LandingDown")));
	TestEqual(TEXT("空中落地复用 DownHold Section"), Config->DownHoldSection, FName(TEXT("DownHold")));
	TestEqual(TEXT("地面 Hold Section"), Config->DownHoldSection, FName(TEXT("DownHold")));

	FADEnemyHitReactionSnapshot Snapshot;
	Snapshot.bActionFrozen = true;
	TestFalse(TEXT("单独冻结不得被识别为受击流程"), Snapshot.IsActive());
	Snapshot.ActiveMode = EADEnemyHitReactionMode::Air;
	Snapshot.ActiveStep = EADEnemyHitReactionStep::AirHit;
	Snapshot.ReactionSerial = 1;
	TestTrue(TEXT("Air 模式必须被识别为活动流程"), Snapshot.IsActive());
	Snapshot.ActiveMode = EADEnemyHitReactionMode::Ground;
	Snapshot.ActiveStep = EADEnemyHitReactionStep::GroundDown;
	TestTrue(TEXT("Ground 模式必须被识别为活动流程"), Snapshot.IsActive());

	TestEqual(TEXT("冻结重叠应保留较晚期限"),
		UADEnemyHitReactionComponent::ResolveExtendedFreezeRemaining(0.8f, 0.2f), 0.8f);
	TestEqual(TEXT("更长的新冻结应延长期限"),
		UADEnemyHitReactionComponent::ResolveExtendedFreezeRemaining(0.2f, 0.8f), 0.8f);
	TestEqual(TEXT("非正冻结时长不得产生负剩余"),
		UADEnemyHitReactionComponent::ResolveExtendedFreezeRemaining(0.0f, -1.0f), 0.0f);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
