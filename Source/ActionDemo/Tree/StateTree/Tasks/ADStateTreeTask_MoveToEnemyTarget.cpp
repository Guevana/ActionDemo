#include "Tree/StateTree/Tasks/ADStateTreeTask_MoveToEnemyTarget.h"
#include "AI/ADEnemyAIController.h"
#include "Navigation/PathFollowingComponent.h"
#include "StateTreeExecutionContext.h"
#include "Character/Enemy/ADEnemyCharacter.h"
#include "Components/Combat/ADEnemyCombatBehaviorComponent.h"
#include "Components/Combat/ADEnemyHitReactionComponent.h"
#include "Tree/StateTree/ADStateTreeContextHelpers.h"

UADStateTreeTask_MoveToEnemyTarget::UADStateTreeTask_MoveToEnemyTarget(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	bShouldCallTick = true;
}
AADEnemyAIController* UADStateTreeTask_MoveToEnemyTarget::ResolveEnemyController(FStateTreeExecutionContext& Context) const
{
	AActor* Owner = GetOwnerActor(Context);
	if (auto* Controller = Cast<AADEnemyAIController>(Owner)) return Controller;
	const auto* Character = ADStateTreeContextHelpers::ResolveCharacter(Owner);
	return Character ? Cast<AADEnemyAIController>(Character->GetController()) : nullptr;
}
EStateTreeRunStatus UADStateTreeTask_MoveToEnemyTarget::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition)
{
	Super::EnterState(Context, Transition); MoveRequest = FAIRequestID::InvalidRequest;
	return UpdateMove(Context);
}
EStateTreeRunStatus UADStateTreeTask_MoveToEnemyTarget::Tick(FStateTreeExecutionContext& Context, float DeltaTime)
{
	Super::Tick(Context, DeltaTime); return UpdateMove(Context);
}
EStateTreeRunStatus UADStateTreeTask_MoveToEnemyTarget::UpdateMove(FStateTreeExecutionContext& Context)
{
	auto* Controller = ResolveEnemyController(Context);
	auto* Enemy = Controller ? Cast<AADEnemyCharacter>(Controller->GetPawn()) : nullptr;
	if (!Enemy || !Controller->HasCombatTarget() || Enemy->IsDead()) return EStateTreeRunStatus::Failed;
	if (Enemy->GetEnemyHitReactionComponent()->IsActionFrozen()) return EStateTreeRunStatus::Running;
	if (Controller->IsControlledEnemyHitReacting()) return EStateTreeRunStatus::Failed;
	if (Controller->IsTargetInAttackRange()) return EStateTreeRunStatus::Succeeded;
	auto* Behavior = Enemy->GetCombatBehaviorComponent();
	const FVector TargetLocation = Controller->GetCombatTarget()->GetActorLocation();
	const auto* Path = Controller->GetPathFollowingComponent();
	const bool bMoving = Path && MoveRequest.IsValid() && Path->GetCurrentRequestId() == MoveRequest
		&& Controller->GetMoveStatus() == EPathFollowingStatus::Moving;
	if (bMoving && FVector::DistSquared2D(TargetLocation, LastTargetLocation) <= FMath::Square(100.f)) return EStateTreeRunStatus::Running;
	if (!Behavior->CanRetryMovement()) return EStateTreeRunStatus::Running;
	FAIMoveRequest Request(TargetLocation);
	Request.SetAcceptanceRadius(bUseAttackRangeAsAcceptanceRadius ? Controller->GetAttackRange() : AcceptanceRadius);
	Request.SetUsePathfinding(true); Request.SetAllowPartialPath(false);
	// 决策使用中心距离，导航不能再叠加角色胶囊半径。
	Request.SetReachTestIncludesAgentRadius(false); Request.SetReachTestIncludesGoalRadius(false);
	const auto Result = Controller->MoveTo(Request);
	MoveRequest = Result.MoveId; LastTargetLocation = TargetLocation;
	Behavior->DelayMovement(.5f);
	return EStateTreeRunStatus::Running;
}
void UADStateTreeTask_MoveToEnemyTarget::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition)
{
	if (auto* Controller = ResolveEnemyController(Context))
		if (auto* Path = Controller->GetPathFollowingComponent(); Path && MoveRequest.IsValid() && Path->GetCurrentRequestId() == MoveRequest)
			Path->AbortMove(*this, FPathFollowingResultFlags::OwnerFinished, MoveRequest);
	MoveRequest = FAIRequestID::InvalidRequest; Super::ExitState(Context, Transition);
}
