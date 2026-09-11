#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"
#include <limits>
#include "Misc/ScopeExit.h"
#include "Misc/DataValidation.h"
#include "Components/Combat/ADCombatTimeComponent.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Components/Combat/ADHitDetectionProfile.h"
#include "Components/Combat/ADDefenseComponent.h"
#include "Character/Base/ADCharacterBase.h"
#include "Animation/Notifies/ADAnimNotifyState_HitDetection.h"
#include "Core/Tags/ADGameplayTags.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADHitStopValidationTest, "ActionDemo.Time.Profile.Validation", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FADHitStopValidationTest::RunTest(const FString& Parameters)
{
	auto* Profile = NewObject<UADHitDetectionProfile>();
	TestFalse(TEXT("旧资产默认关闭"), Profile->HitStop.bEnabled);
	FDataValidationContext Valid;
	TestEqual(TEXT("默认参数合法"), Profile->IsDataValid(Valid), EDataValidationResult::Valid);
	Profile->HitStop.TargetTimeScale = 0.f;
	FDataValidationContext Zero;
	TestEqual(TEXT("拒绝零倍率"), Profile->IsDataValid(Zero), EDataValidationResult::Invalid);
	Profile->HitStop.TargetTimeScale = 1.f;
	Profile->HitStop.AttackerDurationSeconds = 0.201f;
	TestFalse(TEXT("拒绝超长停顿"), Profile->HitStop.IsValid());
	Profile->HitStop.AttackerDurationSeconds = 0.f;
	TestTrue(TEXT("允许关闭单侧"), Profile->HitStop.IsValid());
	Profile->HitStop.TargetDurationSeconds = std::numeric_limits<float>::infinity();
	TestFalse(TEXT("拒绝非有限时长"), Profile->HitStop.IsValid());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADCombatTimeRequestsTest, "ActionDemo.Time.Runtime.Requests", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FADCombatTimeRequestsTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	ON_SCOPE_EXIT { GEngine->DestroyWorldContext(World); World->DestroyWorld(false); };
	auto* Source = World->SpawnActor<AADCharacterBase>();
	auto* Target = World->SpawnActor<AADCharacterBase>();
	auto* Other = World->SpawnActor<AADCharacterBase>();
	Source->DispatchBeginPlay(); Target->DispatchBeginPlay(); Other->DispatchBeginPlay();
	auto* Time = Source->GetCombatTimeComponent();
	auto* Combat = Source->GetCombatComponent();
	const FGameplayTag Action = ADGameplayTags::Event_Hit_Confirm;
	const int32 Serial = Combat->NotifyActionStartedWithContext(Action, nullptr);
	FADCombatHitEventData Hit;
	Hit.InstigatorCharacter = Source; Hit.TargetCharacter = Target;
	Hit.SourceActionTag = Action; Hit.SourceActionSerial = Serial;
	Hit.WindowIdentity.ActionSerial = Serial;
	Hit.WindowIdentity.Notify = NewObject<UADAnimNotifyState_HitDetection>();
	Hit.WindowIdentity.Occurrence = 1;
	Hit.HitStop.bEnabled = true;
	Time->SetBaseTimeScale(0.75f);
	Combat->HandleHitConfirmed(Hit);
	TestEqual(TEXT("基值与卡肉合成"), Source->CustomTimeDilation, 0.075f);
	TestEqual(TEXT("受击方独立减速"), Target->CustomTimeDilation, 0.1f);
	TestEqual(TEXT("其他角色不变"), Other->CustomTimeDilation, 1.f);
	const double Expiry = Time->Requests[0].ExpiresAt;
	Hit.TargetCharacter = Other;
	Combat->HandleHitConfirmed(Hit);
	TestEqual(TEXT("群攻来源仅一个请求"), Time->Requests.Num(), 1);
	TestEqual(TEXT("群攻不刷新来源到期"), Time->Requests[0].ExpiresAt, Expiry);
	TestEqual(TEXT("第二个目标独立减速"), Other->CustomTimeDilation, 0.1f);

	const uint64 Sequence = Time->AcquireSequenceCompensation();
	Time->UpdateSequenceCompensation(Sequence, 10.f);
	TestTrue(TEXT("Sequence 保留卡肉"), FMath::IsNearlyEqual(Source->CustomTimeDilation, 0.75f));
	Time->ReleaseSequenceCompensation(Sequence);
	TestEqual(TEXT("Sequence 结束保留卡肉"), Source->CustomTimeDilation, 0.075f);

	Hit.WindowIdentity.Occurrence = 2;
	Hit.HitStop.AttackerTimeScale = 0.05f;
	Hit.HitStop.AttackerDurationSeconds = 0.02f;
	Combat->HandleHitConfirmed(Hit);
	TestEqual(TEXT("新窗口允许独立请求"), Time->Requests.Num(), 2);
	TestEqual(TEXT("取最强减速而非相乘"), Source->CustomTimeDilation, 0.0375f);
	Time->AdvanceHitStopClock(Time->LastRealTime + 0.025, false);
	Time->ApplyTimeScale();
	TestEqual(TEXT("强请求结束后弱请求仍在"), Source->CustomTimeDilation, 0.075f);
	Time->AdvanceHitStopClock(Time->LastRealTime + 0.1, false);
	Time->ApplyTimeScale();
	TestEqual(TEXT("所有请求结束恢复基值"), Source->CustomTimeDilation, 0.75f);
	Hit.WindowIdentity.Occurrence = 1;
	Combat->HandleHitConfirmed(Hit);
	TestEqual(TEXT("到期后同窗口仍不可重触发"), Time->Requests.Num(), 0);

	Hit.WindowIdentity.Occurrence = 3;
	Combat->HandleHitConfirmed(Hit);
	Combat->NotifyActionEndedByContext(Action, Serial);
	TestEqual(TEXT("动作结束立即恢复来源"), Source->CustomTimeDilation, 0.75f);
	TestTrue(TEXT("来源动作结束不清目标请求"), Other->CustomTimeDilation < 1.f);
	const int32 NewSerial = Combat->NotifyActionStartedWithContext(Action, nullptr);
	Combat->HandleHitConfirmed(Hit);
	TestEqual(TEXT("迟到命中不能拖慢新动作"), Source->CustomTimeDilation, 0.75f);
	Hit.SourceActionSerial = NewSerial; Hit.WindowIdentity.ActionSerial = NewSerial;
	Hit.WindowIdentity = Source->GetAttackPredictionComponent()->BeginWindow(Hit.WindowIdentity.Notify.Get(), NewSerial);
	Hit.TargetCharacter = Target;
	FADDefenseResult Defense;
	Defense.bSucceeded = true;
	FADPredictedHit Predicted; Predicted.Source = Source; Predicted.Window = Hit.WindowIdentity;
	Defense.Hits.Add(Predicted);
	Target->GetDefenseComponent()->CommitDefenseResult(Defense);
	TestFalse(TEXT("已抵消窗口不能再次发奖"), Target->GetDefenseComponent()->CommitPerfectDodge(Defense, .2f, .35f).bSucceeded);
	Combat->HandleHitConfirmed(Hit);
	TestEqual(TEXT("抵消命中不产生来源卡肉"), Source->CustomTimeDilation, 0.75f);
	Hit.WindowIdentity.Occurrence++;
	Combat->HandleHitConfirmed(Hit);
	Target->HandleDeath();
	TestEqual(TEXT("死亡目标立即恢复"), Target->CustomTimeDilation, 1.f);
	TestTrue(TEXT("致死接触保留来源反馈"), Source->CustomTimeDilation < 0.75f);
	Source->HandleDeath();
	TestEqual(TEXT("来源死亡恢复基值"), Source->CustomTimeDilation, 0.75f);
	TestEqual(TEXT("死亡角色不接受新慢放"), Time->RequestTimedSlow(.2f, .35f), uint64(0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADCombatTimeClockTest, "ActionDemo.Time.Runtime.Clocks", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FADCombatTimeClockTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	ON_SCOPE_EXIT { GEngine->DestroyWorldContext(World); World->DestroyWorld(false); };
	auto* Source = World->SpawnActor<AADCharacterBase>();
	auto* Time = Source->GetCombatTimeComponent();
	Time->InitializeClock();
	Time->LastRealTime = 0.;
	Time->AdvanceHitStopClock(0.03, false);
	Time->AdvanceHitStopClock(2., true);
	Time->AdvanceHitStopClock(3., false);
	TestTrue(TEXT("暂停与恢复间隔不计入"), FMath::IsNearlyEqual(Time->HitStopTime, 0.03));
	Time->AdvanceHitStopClock(3.02, false);
	TestTrue(TEXT("恢复后继续真实时间"), FMath::IsNearlyEqual(Time->HitStopTime, 0.05));
	// 模拟 World 已被切图/GC 解除，但组件仍需收尾的路径。
	auto* Detached = NewObject<AADCharacterBase>();
	auto* DetachedTime = Detached->GetCombatTimeComponent();
	DetachedTime->bClockInitialized = true;
	DetachedTime->ResetTimeState();
	TestEqual(TEXT("无 World 清理不解引用旧时钟"), DetachedTime->GetCharacterTimeSeconds(), 0.);
	Time->SetBaseTimeScale(0.5f);
	Time->LastWorldTime = World->GetTimeSeconds() - 0.2;
	const double Before = Time->GetCharacterTimeSeconds();
	TestTrue(TEXT("动作时钟使用角色倍率"), FMath::IsNearlyEqual(Before, 0.1));
	Time->LastWorldTime = World->GetTimeSeconds() - 0.1;
	Time->SetBaseTimeScale(1.f);
	TestTrue(TEXT("改倍率前结算旧段"), FMath::IsNearlyEqual(Time->GetCharacterTimeSeconds(), 0.15));
	TestEqual(TEXT("同帧多次查询不重复累计"), Time->GetCharacterTimeSeconds(), Time->GetCharacterTimeSeconds());
	for (const int32 FPS : {30, 60, 120})
	{
		Time->HitStopTime = 0.; Time->LastRealTime = 0.;
		UADCombatTimeComponent::FRequest Request; Request.Scale = 0.1f; Request.ExpiresAt = 0.05;
		Time->Requests.Add(Request);
		int32 Frames = 0;
		while (!Time->Requests.IsEmpty() && Frames < FPS)
		{
			Time->AdvanceHitStopClock(static_cast<double>(++Frames) / FPS, false);
		}
		TestTrue(TEXT("各帧率到期误差不超过一帧"), Time->HitStopTime >= 0.05 && Time->HitStopTime <= 0.05 + 1. / FPS);
	}
	Time->ResetTimeState();
	Time->LastRealTime = FPlatformTime::Seconds();
	Time->SetBaseTimeScale(.75f);
	const uint64 First = Time->RequestTimedSlow(.2f, .35f);
	const uint64 Second = Time->RequestTimedSlow(.4f, .7f);
	TestTrue(TEXT("慢放请求具有独立身份"), First && Second && First != Second);
	TestTrue(TEXT("重叠慢放取最小值"), FMath::IsNearlyEqual(Source->CustomTimeDilation, .15f));
	Time->ClearAttackerRequests(1);
	TestTrue(TEXT("动作结束保留防御奖励"), FMath::IsNearlyEqual(Source->CustomTimeDilation, .15f));
	const uint64 Compensation = Time->AcquireSequenceCompensation();
	Time->UpdateSequenceCompensation(Compensation, 5.f);
	TestTrue(TEXT("Sequence 补偿仍合成慢放"), FMath::IsNearlyEqual(Source->CustomTimeDilation, .75f));
	Time->ReleaseSequenceCompensation(Compensation);
	const double BeforePause = Time->HitStopTime;
	Time->AdvanceHitStopClock(Time->LastRealTime + 5., true);
	Time->AdvanceHitStopClock(Time->LastRealTime + 5., false);
	TestEqual(TEXT("慢放暂停安全"), Time->HitStopTime, BeforePause);
	Time->AdvanceHitStopClock(Time->LastRealTime + .36, false); Time->ApplyTimeScale();
	TestTrue(TEXT("第一请求到期不释放第二请求"), FMath::IsNearlyEqual(Source->CustomTimeDilation, .3f));
	Time->ReleaseTimedSlow(First);
	TestTrue(TEXT("迟到释放不影响存活请求"), FMath::IsNearlyEqual(Source->CustomTimeDilation, .3f));
	Time->AdvanceHitStopClock(Time->LastRealTime + .35, false); Time->ApplyTimeScale();
	TestEqual(TEXT("全部到期恢复基础倍率"), Source->CustomTimeDilation, .75f);
	TestEqual(TEXT("拒绝零倍率"), Time->RequestTimedSlow(0, .35f), uint64(0));
	TestEqual(TEXT("拒绝非有限时长"), Time->RequestTimedSlow(.2f, std::numeric_limits<float>::infinity()), uint64(0));
	// 多个预测窗口属于同一来袭角色时，只给双方各一个独立奖励请求。
	auto* Defender = World->SpawnActor<AADCharacterBase>();
	const int32 AttackSerial = Source->GetCombatComponent()->NotifyActionStartedWithContext(ADGameplayTags::Ability_Enemy_Elite_Probe, nullptr);
	FADDefenseResult Result; Result.bSucceeded = true;
	for (int32 I = 0; I < 2; ++I)
	{
		FADPredictedHit Hit; Hit.Source = Source;
		Hit.Window = Source->GetAttackPredictionComponent()->BeginWindow(NewObject<UADAnimNotifyState_HitDetection>(), AttackSerial);
		Result.Hits.Add(Hit); Result.Hits.Add(Hit);
	}
	Time->LastRealTime = FPlatformTime::Seconds();
	const auto Committed = Defender->GetDefenseComponent()->CommitPerfectDodge(Result, .2f, .35f);
	TestEqual(TEXT("重复窗口只登记一次"), Committed.Hits.Num(), 2);
	TestEqual(TEXT("同一来袭来源去重"), Time->TimedSlows.Num(), 1);
	TestEqual(TEXT("防御方只领取一次"), Defender->GetCombatTimeComponent()->TimedSlows.Num(), 1);
	TestFalse(TEXT("重复防御回调不奖励"), Defender->GetDefenseComponent()->CommitPerfectDodge(Result, .2f, .35f).bSucceeded);
	Source->GetCombatComponent()->NotifyActionEndedByContext(ADGameplayTags::Ability_Enemy_Elite_Probe, AttackSerial);
	TestEqual(TEXT("来源动作结束不提前撤销慢放奖励"), Time->TimedSlows.Num(), 1);
	Defender->HandleDeath(); TestEqual(TEXT("防御方死亡只清理自身"), Defender->GetCombatTimeComponent()->TimedSlows.Num(), 0);
	TestEqual(TEXT("另一角色请求仍独立存活"), Time->TimedSlows.Num(), 1);
	return true;
}
#endif
