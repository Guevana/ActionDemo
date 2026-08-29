#include "Tree/StateTree/Conditions/ADStateTreeCondition_EnemyHitReactionRequest.h"

#include "Character/Enemy/ADEnemyCharacter.h"
#include "Components/Combat/ADEnemyHitReactionComponent.h"
#include "StateTreeExecutionContext.h"
#include "Tree/StateTree/ADStateTreeContextHelpers.h"

bool UADStateTreeCondition_EnemyHitReactionRequest::TestCondition(FStateTreeExecutionContext& Context) const
{
	const AADEnemyCharacter* Enemy = Cast<AADEnemyCharacter>(
		ADStateTreeContextHelpers::ResolveCharacter(GetOwnerActor(Context)));
	const UADEnemyHitReactionComponent* Component = Enemy != nullptr ? Enemy->GetEnemyHitReactionComponent() : nullptr;
	return Component != nullptr
		&& !Component->IsActionFrozen()
		&& Component->GetReactionSnapshot().PendingRequestType == ExpectedRequest;
}
