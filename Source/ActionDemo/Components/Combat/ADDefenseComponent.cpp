#include "Components/Combat/ADDefenseComponent.h"
#include "Character/Base/ADCharacterBase.h"
#include "Character/Enemy/ADEnemyCharacter.h"
#include "EngineUtils.h"
#include "Core/ADLog.h"
#include "Components/Combat/ADActionFreezableInterface.h"
#include "Components/Combat/ADCombatTimeComponent.h"

FADDefenseResult UADDefenseComponent::QueryIncomingHits(float Horizon) const
{
	FADDefenseResult Result;
	auto* Target = Cast<AADCharacterBase>(GetOwner());
	if (!GetWorld() || !IsValid(Target) || Target->IsDead() || !FMath::IsFinite(Horizon) || Horizon <= 0 || Horizon > 1.f)
	{ Result.FailureReason = TEXT("Invalid target or horizon (0,1]"); return Result; }
	for (TActorIterator<AADEnemyCharacter> Enemy(GetWorld()); Enemy; ++Enemy)
	{
		Enemy->GetAttackPredictionComponent()->Query(Target, Horizon, Result.Hits, Result.FailureReason);
	}
	Result.Hits.RemoveAll([&](const FADPredictedHit& H){ return IsSuppressed(H.Source, H.Window); });
	Result.Hits.StableSort([](const FADPredictedHit& A, const FADPredictedHit& B){ return A.TimeToImpact < B.TimeToImpact; });
	Result.bSucceeded = !Result.Hits.IsEmpty();
	if (Result.bSucceeded) Result.FailureReason.Reset();
	else if (Result.FailureReason.IsEmpty()) Result.FailureReason = TEXT("No incoming hit");
	return Result;
}
FADDefenseResult UADDefenseComponent::TryResolveDefense(float Horizon, float SourceFreezeDuration)
{
	FADDefenseResult Result = CommitDefenseResult(QueryIncomingHits(Horizon));
	TSet<AADCharacterBase*> Sources;
	for (const auto& Hit : Result.Hits)
	{
		if (Sources.Contains(Hit.Source) || !Hit.Source->GetClass()->ImplementsInterface(UADActionFreezableInterface::StaticClass())) continue;
		Sources.Add(Hit.Source);
		if (FMath::IsFinite(SourceFreezeDuration) && SourceFreezeDuration > 0.f)
			IADActionFreezableInterface::Execute_FreezeCurrentAction(Hit.Source, SourceFreezeDuration);
	}
	UE_LOG(LogActionDemo, Verbose, TEXT("Defense: %s Hits=%d Reason=%s"), *GetNameSafe(GetOwner()), Result.Hits.Num(), *Result.FailureReason);
	return Result;
}
bool UADDefenseComponent::IsSuppressed(AADCharacterBase* Source, const FADHitWindowIdentity& Window) const
{
	return Source && Window.IsValid() && Source->GetAttackPredictionComponent()->IsWindowLive(Window)
		&& Suppressed.ContainsByPredicate([&](const FADPredictedHit& H){ return H.Source == Source && H.Window == Window; });
}

FADDefenseResult UADDefenseComponent::CommitDefenseResult(const FADDefenseResult& Result)
{
	// 完美闪避直接提交已读取的结果，必须和弹刀共用过期清理。
	Suppressed.RemoveAll([](const FADPredictedHit& Hit)
	{
		return !IsValid(Hit.Source) || !Hit.Source->GetAttackPredictionComponent()->IsWindowLive(Hit.Window);
	});
	FADDefenseResult Committed;
	const auto* Defender = Cast<AADCharacterBase>(GetOwner());
	if (!Defender || Defender->IsDead() || !Result.bSucceeded) return Committed;
	for (const auto& Hit : Result.Hits)
		if (IsValid(Hit.Source) && !Hit.Source->IsDead() && Hit.Source != Defender && Hit.Source->GetWorld() == GetWorld()
			&& Hit.Source->GetAttackPredictionComponent()->IsWindowLive(Hit.Window) && !IsSuppressed(Hit.Source, Hit.Window))
		{
			Suppressed.Add(Hit);
			Committed.Hits.Add(Hit);
		}
	Committed.bSucceeded = !Committed.Hits.IsEmpty();
	Committed.FailureReason = Committed.bSucceeded ? FString() : TEXT("No new live defense windows");
	return Committed;
}

FADDefenseResult UADDefenseComponent::CommitPerfectDodge(const FADDefenseResult& Result, float Scale, float Duration)
{
	FADDefenseResult Committed = CommitDefenseResult(Result);
	if (!Committed.bSucceeded) return Committed;
	TSet<AADCharacterBase*> Participants;
	Participants.Add(CastChecked<AADCharacterBase>(GetOwner()));
	for (const auto& Hit : Committed.Hits) Participants.Add(Hit.Source);
	for (auto* Participant : Participants) Participant->GetCombatTimeComponent()->RequestTimedSlow(Scale, Duration);
	return Committed;
}
