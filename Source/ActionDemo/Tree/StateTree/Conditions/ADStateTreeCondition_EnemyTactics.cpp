#include "Tree/StateTree/Conditions/ADStateTreeCondition_EnemyTactics.h"
#include "Tree/StateTree/ADStateTreeContextHelpers.h"
#include "Character/Enemy/ADEnemyCharacter.h"
#include "Character/Enemy/ADEnemyConfigData.h"
#include "AI/ADEnemyAIController.h"
#include "Components/Combat/ADEnemyHitReactionComponent.h"
#include "StateTreeExecutionContext.h"

bool UADStateTreeCondition_EnemyTactics::TestCondition(FStateTreeExecutionContext& Context) const
{
	const auto* Enemy = Cast<AADEnemyCharacter>(ADStateTreeContextHelpers::ResolveCharacter(GetOwnerActor(Context)));
	const auto* Controller = Enemy ? Cast<AADEnemyAIController>(Enemy->GetController()) : nullptr;
	if (!Enemy || !Controller) return false;
	const bool bTarget = Controller->HasCombatTarget();
	const auto* Config = Enemy->GetEnemyConfig();
	switch (Condition)
	{
	case EADEnemyTacticCondition::Dead: return Enemy->IsDead();
	case EADEnemyTacticCondition::HitReacting:
		return !Enemy->GetEnemyHitReactionComponent()->IsActionFrozen() && Enemy->GetEnemyHitReactionComponent()->GetReactionSnapshot().IsActive();
	case EADEnemyTacticCondition::HasTarget: return bTarget;
	case EADEnemyTacticCondition::NoTarget: return !bTarget;
	case EADEnemyTacticCondition::TooClose:
		return bTarget && Config && FVector::Dist2D(Enemy->GetActorLocation(), Controller->GetCombatTarget()->GetActorLocation()) < Config->CloseDistance;
	case EADEnemyTacticCondition::NeedsApproach:
		if (!bTarget || !Config) return false;
		{
			float MaxReach = Config->ApproachDistance;
			for (const auto& Attack : Config->Attacks) MaxReach = FMath::Max(MaxReach, Attack.MaxDistance);
			return !Controller->HasAttackLineOfSight() || FVector::Dist2D(Enemy->GetActorLocation(), Controller->GetCombatTarget()->GetActorLocation()) > MaxReach;
		}
	default: return false;
	}
}
