#include "Components/Combat/ADCombatTimeComponent.h"
#include "Character/Base/ADCharacterBase.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"

UADCombatTimeComponent::UADCombatTimeComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.bTickEvenWhenPaused = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void UADCombatTimeComponent::BeginPlay()
{
	Super::BeginPlay();
	InitializeClock();
	if (auto* Character = Cast<AADCharacterBase>(GetOwner()))
	{
		Character->GetCombatComponent()->OnCombatHitConfirmed.AddUniqueDynamic(this, &ThisClass::HandleCombatHitConfirmed);
	}
}

void UADCombatTimeComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	if (auto* Character = Cast<AADCharacterBase>(GetOwner()))
	{
		Character->GetCombatComponent()->OnCombatHitConfirmed.RemoveDynamic(this, &ThisClass::HandleCombatHitConfirmed);
	}
	ResetTimeState();
	Super::EndPlay(Reason);
}

void UADCombatTimeComponent::InitializeClock()
{
	if (bClockInitialized || !GetOwner() || !GetWorld()) return;
	bClockInitialized = true;
	BaseTimeScale = GetOwner()->CustomTimeDilation;
	LastWorldTime = GetWorld()->GetTimeSeconds();
	LastRealTime = FPlatformTime::Seconds();
	bWasPaused = GetWorld()->IsPaused();
}

void UADCombatTimeComponent::SettleCharacterClock()
{
	InitializeClock();
	// GC/切图阶段可能先解除 World，再调用组件 EndPlay。
	const UWorld* World = GetWorld();
	if (!bClockInitialized || !World || !GetOwner()) return;
	const double Now = World->GetTimeSeconds();
	CharacterTime += FMath::Max(0., Now - LastWorldTime) * GetOwner()->CustomTimeDilation;
	LastWorldTime = Now;
}

double UADCombatTimeComponent::GetCharacterTimeSeconds()
{
	SettleCharacterClock();
	return CharacterTime;
}

float UADCombatTimeComponent::GetBaseTimeScale()
{
	InitializeClock();
	return BaseTimeScale;
}

void UADCombatTimeComponent::SetBaseTimeScale(float Scale)
{
	if (!FMath::IsFinite(Scale) || Scale <= 0.f) return;
	SettleCharacterClock();
	BaseTimeScale = Scale;
	ApplyTimeScale();
}

uint64 UADCombatTimeComponent::AcquireSequenceCompensation()
{
	InitializeClock();
	const uint64 Handle = ++NextSequenceHandle;
	SequenceCompensations.Add(Handle, 1.f);
	return Handle;
}

void UADCombatTimeComponent::UpdateSequenceCompensation(uint64 Handle, float Scale)
{
	if (!FMath::IsFinite(Scale) || Scale <= 0.f) return;
	if (float* Existing = SequenceCompensations.Find(Handle))
	{
		*Existing = Scale;
		ApplyTimeScale();
	}
}

void UADCombatTimeComponent::ReleaseSequenceCompensation(uint64 Handle)
{
	if (SequenceCompensations.Remove(Handle)) ApplyTimeScale();
}

uint64 UADCombatTimeComponent::RequestTimedSlow(float Scale, float Duration)
{
	const auto* Character = Cast<AADCharacterBase>(GetOwner());
	if (!GetWorld() || !Character || Character->IsDead() || !FMath::IsFinite(Scale)
		|| !FMath::IsFinite(Duration) || Scale <= 0.f || Scale >= 1.f || Duration <= 0.f) return 0;
	InitializeClock();
	AdvanceHitStopClock(FPlatformTime::Seconds(), GetWorld()->IsPaused());
	const uint64 Handle = ++NextSlowHandle;
	TimedSlows.Add(Handle, {Scale, HitStopTime + Duration});
	ApplyTimeScale();
	return Handle;
}

void UADCombatTimeComponent::ReleaseTimedSlow(uint64 Handle)
{
	if (TimedSlows.Remove(Handle)) ApplyTimeScale();
}

bool UADCombatTimeComponent::FRequest::Matches(const FRequest& Other) const
{
	return Source == Other.Source && Notify == Other.Notify && Serial == Other.Serial
		&& Occurrence == Other.Occurrence && bAttacker == Other.bAttacker;
}

void UADCombatTimeComponent::PruneConsumedWindows()
{
	ConsumedWindows.RemoveAll([](const FRequest& Request)
	{
		return !Request.Source.IsValid() || Request.Source->IsDead()
			|| !Request.Notify.IsValid();
	});
}

void UADCombatTimeComponent::AddHitStop(const FADCombatHitEventData& Hit, bool bAttacker)
{
	const auto* Character = Cast<AADCharacterBase>(GetOwner());
	if (!Character || Character->IsDead() || !Hit.HitStop.bEnabled || !Hit.HitStop.IsValid()
		|| !Hit.WindowIdentity.IsValid() || Hit.WindowIdentity.ActionSerial != Hit.SourceActionSerial) return;
	const float Scale = bAttacker ? Hit.HitStop.AttackerTimeScale : Hit.HitStop.TargetTimeScale;
	const float Duration = bAttacker ? Hit.HitStop.AttackerDurationSeconds : Hit.HitStop.TargetDurationSeconds;
	if (Duration <= 0.f || Scale >= 1.f) return;
	InitializeClock();
	AdvanceHitStopClock(FPlatformTime::Seconds(), GetWorld()->IsPaused());
	ApplyTimeScale();
	PruneConsumedWindows();
	// 目标侧保留最近收到的来源 Serial，避免动作结束后迟到的同窗口再次触发。
	if (ConsumedWindows.ContainsByPredicate([&](const FRequest& Previous)
		{ return Previous.Source == Hit.InstigatorCharacter && Previous.Serial > Hit.SourceActionSerial; })) return;
	ConsumedWindows.RemoveAll([&](const FRequest& Previous)
		{ return Previous.Source == Hit.InstigatorCharacter && Previous.Serial < Hit.SourceActionSerial; });
	FRequest Request;
	Request.Source = Hit.InstigatorCharacter;
	Request.Notify = Hit.WindowIdentity.Notify;
	Request.Serial = Hit.SourceActionSerial;
	Request.Occurrence = Hit.WindowIdentity.Occurrence;
	Request.bAttacker = bAttacker;
	if (ConsumedWindows.ContainsByPredicate([&](const FRequest& Previous) { return Previous.Matches(Request); })) return;
	Request.Scale = Scale;
	Request.ExpiresAt = HitStopTime + Duration;
	ConsumedWindows.Add(Request);
	Requests.Add(Request);
	ApplyTimeScale();
}

void UADCombatTimeComponent::HandleCombatHitConfirmed(const FADCombatHitEventData& HitData)
{
	AADCharacterBase* Source = HitData.InstigatorCharacter;
	AADCharacterBase* Target = HitData.TargetCharacter;
	if (Source != GetOwner() || !IsValid(Source) || !IsValid(Target) || Source->IsDead() || Target->IsDead()) return;
	if (Source->GetCombatComponent()->IsCurrentActionContext(HitData.SourceActionTag, HitData.SourceActionSerial))
	{
		AddHitStop(HitData, true);
	}
	Target->GetCombatTimeComponent()->AddHitStop(HitData, false);
}

void UADCombatTimeComponent::AdvanceHitStopClock(double Now, bool bPaused)
{
	// 暂停帧仍更新锚点；恢复首帧不把暂停间隔计入卡肉时长。
	if (!bPaused && !bWasPaused) HitStopTime += FMath::Max(0., Now - LastRealTime);
	LastRealTime = Now;
	bWasPaused = bPaused;
	Requests.RemoveAll([this](const FRequest& Request) { return Request.ExpiresAt <= HitStopTime; });
	for (auto It = TimedSlows.CreateIterator(); It; ++It)
		if (It.Value().ExpiresAt <= HitStopTime) It.RemoveCurrent();
}

void UADCombatTimeComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
	Super::TickComponent(DeltaTime, TickType, TickFunction);
	AdvanceHitStopClock(FPlatformTime::Seconds(), GetWorld()->IsPaused());
	PruneConsumedWindows();
	ApplyTimeScale();
}

void UADCombatTimeComponent::ApplyTimeScale()
{
	SettleCharacterClock();
	float Scale = 1.f;
	for (const FRequest& Request : Requests) Scale = FMath::Min(Scale, Request.Scale);
	for (const auto& Slow : TimedSlows) Scale = FMath::Min(Scale, Slow.Value.Scale);
	for (const auto& Compensation : SequenceCompensations) Scale *= Compensation.Value;
	if (AActor* Owner = GetOwner()) Owner->CustomTimeDilation = BaseTimeScale * Scale;
	SetComponentTickEnabled(!Requests.IsEmpty() || !TimedSlows.IsEmpty());
}

void UADCombatTimeComponent::ClearAttackerRequests(int32 ActionSerial)
{
	Requests.RemoveAll([ActionSerial](const FRequest& Request) { return Request.bAttacker && Request.Serial == ActionSerial; });
	ConsumedWindows.RemoveAll([ActionSerial](const FRequest& Request) { return Request.bAttacker && Request.Serial == ActionSerial; });
	ApplyTimeScale();
}

void UADCombatTimeComponent::ResetTimeState()
{
	Requests.Reset();
	TimedSlows.Reset();
	ConsumedWindows.Reset();
	SequenceCompensations.Reset();
	ApplyTimeScale();
}
