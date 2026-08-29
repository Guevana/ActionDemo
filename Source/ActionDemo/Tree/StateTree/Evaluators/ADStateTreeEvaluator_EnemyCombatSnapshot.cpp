#include "Tree/StateTree/Evaluators/ADStateTreeEvaluator_EnemyCombatSnapshot.h"

#include "AI/ADEnemyAIController.h"
#include "Character/Base/ADCharacterBase.h"
#include "Character/Enemy/ADEnemyCharacter.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Components/Combat/ADEnemyHitReactionComponent.h"
#include "StateTreeExecutionContext.h"
#include "Tree/StateTree/ADStateTreeContextHelpers.h"

void UADStateTreeEvaluator_EnemyCombatSnapshot::TreeStart(FStateTreeExecutionContext& Context)
{
	Super::TreeStart(Context);
	RefreshSnapshot(Context);
}

void UADStateTreeEvaluator_EnemyCombatSnapshot::Tick(FStateTreeExecutionContext& Context, const float DeltaTime)
{
	Super::Tick(Context, DeltaTime);
	RefreshSnapshot(Context);
}

void UADStateTreeEvaluator_EnemyCombatSnapshot::RefreshSnapshot(FStateTreeExecutionContext& Context)
{
	const AActor* OwnerActor = GetOwnerActor(Context);
	const AADCharacterBase* Character = ADStateTreeContextHelpers::ResolveCharacter(OwnerActor);

	const AADEnemyAIController* EnemyController = Cast<AADEnemyAIController>(OwnerActor);
	if (EnemyController == nullptr && Character != nullptr)
	{
		EnemyController = Cast<AADEnemyAIController>(Character->GetController());
	}

	if (EnemyController != nullptr)
	{
		CombatTarget = EnemyController->GetCombatTarget();
		TargetDistance = EnemyController->GetTargetDistance();
		bHasCombatTarget = EnemyController->HasCombatTarget();
		bIsTargetInAttackRange = EnemyController->IsTargetInAttackRange();
		bIsDead = EnemyController->IsControlledEnemyDead();
	}
	else
	{
		CombatTarget = nullptr;
		TargetDistance = TNumericLimits<float>::Max();
		bHasCombatTarget = false;
		bIsTargetInAttackRange = false;
		bIsHitReacting = false;
		bIsDead = false;
	}

	bHasActiveAction = Character != nullptr && Character->GetCombatComponent() != nullptr &&
		Character->GetCombatComponent()->GetCombatSnapshot().bHasActiveAction;
	if (Character != nullptr)
	{
		bIsDead = bIsDead || Character->IsDead();
	}

	const AADEnemyCharacter* Enemy = Cast<AADEnemyCharacter>(Character);
	const UADEnemyHitReactionComponent* ReactionComponent = Enemy != nullptr ? Enemy->GetEnemyHitReactionComponent() : nullptr;
	bIsHitReacting = false;
	if (ReactionComponent != nullptr)
	{
		const FADEnemyHitReactionSnapshot ReactionSnapshot = ReactionComponent->GetReactionSnapshot();
		HitReactionPhase = ReactionSnapshot.ActivePhase;
		PendingHitReactionRequest = ReactionSnapshot.PendingRequestType;
		PendingHitReactionSerial = ReactionSnapshot.PendingRequestSerial;
		ActiveHitReactionSerial = ReactionSnapshot.ActiveReactionSerial;
		AirCycleSerial = ReactionSnapshot.AirCycleSerial;
		bIsActionFrozen = ReactionComponent->IsActionFrozen();
		// 冻结是覆盖层，不能因为 State.Hit.React 标签而误选 HitReaction 分支。
		bIsHitReacting = ReactionSnapshot.HasReactionWork();
	}
	else
	{
		HitReactionPhase = EADEnemyHitReactionPhase::None;
		PendingHitReactionRequest = EADEnemyHitReactionRequestType::None;
		PendingHitReactionSerial = 0;
		ActiveHitReactionSerial = 0;
		AirCycleSerial = 0;
		bIsActionFrozen = false;
	}
}
