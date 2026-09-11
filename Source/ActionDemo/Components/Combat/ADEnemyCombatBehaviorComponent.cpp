#include "Components/Combat/ADEnemyCombatBehaviorComponent.h"
#include "Character/Enemy/ADEnemyCharacter.h"
#include "Components/Combat/ADEnemyHitReactionComponent.h"
#include "Components/Combat/ADCombatComponent.h"

UADEnemyCombatBehaviorComponent::UADEnemyCombatBehaviorComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}
void UADEnemyCombatBehaviorComponent::TickComponent(float DeltaTime, ELevelTick Type, FActorComponentTickFunction* TickFunction)
{
	Super::TickComponent(DeltaTime, Type, TickFunction);
	const auto* Enemy = Cast<AADEnemyCharacter>(GetOwner());
	if (!Enemy || Enemy->IsDead()) { ResetBehavior(); return; }
	if (Enemy->GetEnemyHitReactionComponent()->IsActionFrozen()) return;
	Clock += FMath::Max(0.f, DeltaTime);
}
void UADEnemyCombatBehaviorComponent::RecordStarted(FGameplayTag Tag, int32 Serial)
{
	const auto* Enemy = Cast<AADEnemyCharacter>(GetOwner());
	const auto* Config = Enemy ? Enemy->GetEnemyConfig() : nullptr;
	if (!Config || Serial == INDEX_NONE || Serial == LastSerial
		|| !Enemy->GetCombatComponent()->IsCurrentActionContext(Tag, Serial)) return;
	for (const auto& Attack : Config->Attacks)
		if (Attack.ActionTag == Tag)
		{
			ReadyAt.Add(Tag, Clock + Attack.Cooldown);
			LastAction = Tag; LastSerial = Serial;
			return;
		}
}
void UADEnemyCombatBehaviorComponent::ResetBehavior()
{
	ReadyAt.Reset(); LastAction = FGameplayTag(); LastSerial = INDEX_NONE; Clock = 0.; RetryAt = 0.;
}
bool UADEnemyCombatBehaviorComponent::IsReady(FGameplayTag Tag) const
{
	const double* Time = ReadyAt.Find(Tag);
	return !Time || Clock >= *Time;
}
int32 UADEnemyCombatBehaviorComponent::SelectWeighted(const TArray<FADEnemyAttackOption>& Options, const TArray<int32>& Candidates, FGameplayTag Previous, float UnitRandom)
{
	TArray<int32, TInlineAllocator<8>> Usable;
	bool bHasAlternative = false;
	float Total = 0.f;
	for (int32 Index : Candidates)
	{
		if (!Options.IsValidIndex(Index)) continue;
		Usable.Add(Index);
		if (Options[Index].ActionTag != Previous) bHasAlternative = true;
	}
	if (!bHasAlternative) return Usable.IsEmpty() ? INDEX_NONE : Usable[0];
	for (int32 Index : Usable)
	{
		if (Options[Index].ActionTag == Previous) continue;
		const float Weight = FMath::Max(0.f, Options[Index].Weight);
		Total += Weight;
	}
	if (Total <= 0.f || !FMath::IsFinite(Total)) return INDEX_NONE;
	float Draw = FMath::Clamp(UnitRandom, 0.f, 0.999999f) * Total;
	for (int32 Index : Usable)
	{
		if (Options[Index].ActionTag == Previous) continue;
		Draw -= FMath::Max(0.f, Options[Index].Weight);
		if (Draw < 0.f) return Index;
	}
	return INDEX_NONE;
}
