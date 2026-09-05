#include "Components/Combat/ADDefenseComponent.h"
#include "Character/Base/ADCharacterBase.h"
#include "Character/Enemy/ADEnemyCharacter.h"
#include "UObject/UObjectIterator.h"
#include "Core/ADLog.h"

FADDefenseResult UADDefenseComponent::QueryIncomingHits(float Horizon) const
{
	FADDefenseResult Result;
	auto* Target = Cast<AADCharacterBase>(GetOwner());
	if (!Target || Target->IsDead() || !FMath::IsFinite(Horizon) || Horizon <= 0 || Horizon > 1.f)
	{ Result.FailureReason = TEXT("Invalid target or horizon (0,1]"); return Result; }
	for (TObjectIterator<UADAttackPredictionComponent> It; It; ++It)
	{
		if (It->GetWorld() != GetWorld() || !Cast<AADEnemyCharacter>(It->GetOwner())) continue;
		It->Query(Target, Horizon, Result.Hits, Result.FailureReason);
	}
	Result.Hits.RemoveAll([&](const FADPredictedHit& H){ return IsSuppressed(H.Source, H.Window); });
	Result.Hits.StableSort([](const FADPredictedHit& A, const FADPredictedHit& B){ return A.TimeToImpact < B.TimeToImpact; });
	Result.bSucceeded = !Result.Hits.IsEmpty();
	if (Result.bSucceeded) Result.FailureReason.Reset();
	else if (Result.FailureReason.IsEmpty()) Result.FailureReason = TEXT("No incoming hit");
	return Result;
}
FADDefenseResult UADDefenseComponent::TryResolveDefense(float Horizon)
{
	Suppressed.RemoveAll([](const FADPredictedHit& H)
	{
		return !IsValid(H.Source) || !H.Source->GetAttackPredictionComponent()->IsWindowLive(H.Window);
	});
	FADDefenseResult Result = QueryIncomingHits(Horizon);
	CommitDefenseResult(Result);
	UE_LOG(LogActionDemo, Verbose, TEXT("Defense: %s Hits=%d Reason=%s"), *GetNameSafe(GetOwner()), Result.Hits.Num(), *Result.FailureReason);
	return Result;
}
bool UADDefenseComponent::IsSuppressed(AADCharacterBase* Source, const FADHitWindowIdentity& Window) const
{
	return Source && Window.IsValid() && Source->GetAttackPredictionComponent()->IsWindowLive(Window)
		&& Suppressed.ContainsByPredicate([&](const FADPredictedHit& H){ return H.Source == Source && H.Window == Window; });
}

void UADDefenseComponent::CommitDefenseResult(const FADDefenseResult& Result)
{
 for (const auto& Hit : Result.Hits)
  if (IsValid(Hit.Source) && Hit.Source->GetAttackPredictionComponent()->IsWindowLive(Hit.Window) && !IsSuppressed(Hit.Source, Hit.Window)) Suppressed.Add(Hit);
}
