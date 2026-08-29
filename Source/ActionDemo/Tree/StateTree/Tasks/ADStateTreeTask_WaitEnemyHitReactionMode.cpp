#include "Tree/StateTree/Tasks/ADStateTreeTask_WaitEnemyHitReactionMode.h"

#include "Character/Enemy/ADEnemyCharacter.h"
#include "Components/Combat/ADEnemyHitReactionComponent.h"
#include "StateTreeExecutionContext.h"
#include "Tree/StateTree/ADStateTreeContextHelpers.h"

namespace
{
	EStateTreeRunStatus ResolveModeStatus(
		const UADEnemyHitReactionComponent* Component,
		const EADEnemyHitReactionMode ExpectedMode)
	{
		if (Component == nullptr)
		{
			return EStateTreeRunStatus::Failed;
		}
		const EADEnemyHitReactionMode ActiveMode = Component->GetReactionSnapshot().ActiveMode;
		if (ActiveMode == ExpectedMode)
		{
			return EStateTreeRunStatus::Running;
		}
		return ActiveMode == EADEnemyHitReactionMode::None
			? EStateTreeRunStatus::Succeeded
			: EStateTreeRunStatus::Failed;
	}
}

UADStateTreeTask_WaitEnemyHitReactionMode::UADStateTreeTask_WaitEnemyHitReactionMode(
	const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bShouldCallTick = true;
}

EStateTreeRunStatus UADStateTreeTask_WaitEnemyHitReactionMode::EnterState(
	FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& Transition)
{
	Super::EnterState(Context, Transition);
	const AADEnemyCharacter* Enemy = Cast<AADEnemyCharacter>(
		ADStateTreeContextHelpers::ResolveCharacter(GetOwnerActor(Context)));
	return ResolveModeStatus(Enemy != nullptr ? Enemy->GetEnemyHitReactionComponent() : nullptr, ExpectedMode);
}

EStateTreeRunStatus UADStateTreeTask_WaitEnemyHitReactionMode::Tick(
	FStateTreeExecutionContext& Context,
	const float DeltaTime)
{
	Super::Tick(Context, DeltaTime);
	const AADEnemyCharacter* Enemy = Cast<AADEnemyCharacter>(
		ADStateTreeContextHelpers::ResolveCharacter(GetOwnerActor(Context)));
	return ResolveModeStatus(Enemy != nullptr ? Enemy->GetEnemyHitReactionComponent() : nullptr, ExpectedMode);
}
