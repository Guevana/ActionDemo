#include "Tree/StateTree/Tasks/ADStateTreeTask_EnemyTactics.h"
#include "AI/ADEnemyAIController.h"
#include "Character/Enemy/ADEnemyCharacter.h"
#include "Character/Enemy/ADEnemyConfigData.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Components/Combat/ADEnemyCombatBehaviorComponent.h"
#include "Components/Combat/ADEnemyHitReactionComponent.h"
#include "AbilitySystem/ADAbilitySystemComponent.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "Navigation/PathFollowingComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "StateTreeExecutionContext.h"
#include "Tree/StateTree/ADStateTreeContextHelpers.h"

UADStateTreeTask_EnemyTactics::UADStateTreeTask_EnemyTactics(const FObjectInitializer& Initializer) : Super(Initializer) { bShouldCallTick = true; }
AADEnemyAIController* UADStateTreeTask_EnemyTactics::Resolve(FStateTreeExecutionContext& Context) const
{
	auto* Owner = GetOwnerActor(Context);
	if (auto* Controller = Cast<AADEnemyAIController>(Owner)) return Controller;
	const auto* Character = ADStateTreeContextHelpers::ResolveCharacter(Owner);
	return Character ? Cast<AADEnemyAIController>(Character->GetController()) : nullptr;
}
EStateTreeRunStatus UADStateTreeTask_EnemyTactics::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition)
{
	Super::EnterState(Context, Transition);
	MoveRequest = FAIRequestID::InvalidRequest; bMoveFailed = false;
	auto* Controller = Resolve(Context);
	auto* Enemy = Controller ? Cast<AADEnemyCharacter>(Controller->GetPawn()) : nullptr;
	if (!Enemy || !Controller->HasCombatTarget() || !Controller->UsesCombatTactics()) return EStateTreeRunStatus::Failed;
	LastClock = Enemy->GetCombatBehaviorComponent()->GetBehaviorTime();
	EndAt = LastClock + (Tactic == EADEnemyTactic::Reposition ? FMath::FRandRange(0.6f, 1.f) : 2.f);
	if (Tactic == EADEnemyTactic::SelectAttack)
	{
		SelectedAction = FGameplayTag();
		const auto* Target = Controller->GetCombatTarget();
		const auto* Config = Enemy->GetEnemyConfig();
		const FVector ToTarget = Target->GetActorLocation() - Enemy->GetActorLocation();
		if (!Controller->HasAttackLineOfSight() || FMath::Abs(Enemy->GetActorLocation().Z - Target->GetActorLocation().Z) > Config->MaxAttackHeightDifference)
			return EStateTreeRunStatus::Failed;
		TArray<int32> Candidates;
		for (int32 Index = 0; Index < Config->Attacks.Num(); ++Index)
		{
			const auto& Attack = Config->Attacks[Index];
			if (UADEnemyCombatBehaviorComponent::IsAttackInRange(Attack, ToTarget, Config->MaxAttackHeightDifference)
				&& Enemy->GetCombatBehaviorComponent()->IsReady(Attack.ActionTag)
				&& Enemy->GetADAbilitySystemComponent()->QueryAbilityAvailabilityByActionTag(Attack.ActionTag).bMechanicallyAvailable)
				Candidates.Add(Index);
		}
		const int32 Index = UADEnemyCombatBehaviorComponent::SelectWeighted(Config->Attacks, Candidates,
			Enemy->GetCombatBehaviorComponent()->GetLastStartedAction(), FMath::FRand());
		if (Index == INDEX_NONE) return EStateTreeRunStatus::Failed;
		SelectedAction = Config->Attacks[Index].ActionTag;
		// 选招作为父状态任务保持 Running，输出在 Face/Attack 子状态整个生命周期有效。
		return EStateTreeRunStatus::Running;
	}
	if (Tactic == EADEnemyTactic::Approach || Tactic == EADEnemyTactic::Reposition)
	{
		Enemy->GetCharacterMovement()->MaxWalkSpeed = Tactic == EADEnemyTactic::Approach ? Enemy->GetEnemyConfig()->ChaseSpeed : Enemy->GetEnemyConfig()->WalkSpeed;
		if (!Enemy->GetCombatBehaviorComponent()->CanRetryMovement()) bMoveFailed = true;
		else if (!RequestMove(Controller, Enemy, Tactic == EADEnemyTactic::Reposition)) bMoveFailed = true;
	}
	return EStateTreeRunStatus::Running;
}
bool UADStateTreeTask_EnemyTactics::RequestMove(AADEnemyAIController* Controller, AADEnemyCharacter* Enemy, bool bReposition)
{
	const auto* Config = Enemy->GetEnemyConfig();
	LastTargetLocation = Controller->GetCombatTarget()->GetActorLocation();
	FVector Radial = (Enemy->GetActorLocation() - LastTargetLocation).GetSafeNormal2D();
	if (Radial.IsNearlyZero()) Radial = -Enemy->GetActorForwardVector();
	const float Radius = bReposition ? FMath::FRandRange(Config->ObserveMinDistance, Config->ObserveMaxDistance) : Config->ApproachDistance;
	auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	for (float Angle : {bReposition ? 40.f : 0.f, -40.f, 80.f, -80.f})
	{
		const FVector Destination = LastTargetLocation + Radial.RotateAngleAxis(Angle, FVector::UpVector) * Radius;
		FNavLocation Projected;
		if (!Nav || !Nav->ProjectPointToNavigation(Destination, Projected, FVector(80, 80, 150))) continue;
		auto* Path = UNavigationSystemV1::FindPathToLocationSynchronously(GetWorld(), Enemy->GetActorLocation(), Projected.Location, Controller);
		if (!Path || !Path->IsValid() || Path->IsPartial()) continue;
		FAIMoveRequest Request(Projected.Location);
		Request.SetAcceptanceRadius(15.f); Request.SetUsePathfinding(true); Request.SetAllowPartialPath(false);
		Request.SetReachTestIncludesAgentRadius(false); Request.SetReachTestIncludesGoalRadius(false);
		const auto Result = Controller->MoveTo(Request);
		if (Result.Code == EPathFollowingRequestResult::Failed) continue;
		MoveRequest = Result.MoveId;
		// AlreadyAtGoal 也消耗一次请求；视线仍被遮挡时不能逐帧重发。
		Enemy->GetCombatBehaviorComponent()->DelayMovement(Config->MoveRetryDelay);
		return true;
	}
	Enemy->GetCombatBehaviorComponent()->DelayMovement(Config->MoveRetryDelay);
	return false;
}
EStateTreeRunStatus UADStateTreeTask_EnemyTactics::Update(FStateTreeExecutionContext& Context)
{
	auto* Controller = Resolve(Context);
	auto* Enemy = Controller ? Cast<AADEnemyCharacter>(Controller->GetPawn()) : nullptr;
	if (!Enemy || Enemy->IsDead() || !Controller->HasCombatTarget()) return EStateTreeRunStatus::Failed;
	if (Enemy->GetEnemyHitReactionComponent()->IsActionFrozen()) return EStateTreeRunStatus::Running;
	if (Enemy->GetEnemyHitReactionComponent()->GetReactionSnapshot().IsActive()) return EStateTreeRunStatus::Failed;
	const double Now = Enemy->GetCombatBehaviorComponent()->GetBehaviorTime();
	const float Delta = FMath::Max(0.f, float(Now - LastClock)); LastClock = Now;
	const auto* Config = Enemy->GetEnemyConfig();
	const FVector ToTarget = Controller->GetCombatTarget()->GetActorLocation() - Enemy->GetActorLocation();
	if (!Enemy->GetCombatComponent()->HasActiveAction())
	{
		const float Yaw = FMath::FixedTurn(Enemy->GetActorRotation().Yaw, ToTarget.Rotation().Yaw, Config->TurnSpeed * Delta);
		Enemy->SetActorRotation(FRotator(0, Yaw, 0));
	}
	if (Tactic == EADEnemyTactic::FaceTarget)
	{
		const auto* Attack = Config->Attacks.FindByPredicate([&](const auto& Option) { return Option.ActionTag == ActionToFace; });
		if (!Attack || !Controller->HasAttackLineOfSight() || !UADEnemyCombatBehaviorComponent::IsAttackInRange(*Attack, ToTarget, Config->MaxAttackHeightDifference)
			|| Now >= EndAt) return EStateTreeRunStatus::Failed;
		return FMath::Abs(FMath::FindDeltaAngleDegrees(Enemy->GetActorRotation().Yaw, ToTarget.Rotation().Yaw)) <= Config->FacingTolerance
			? EStateTreeRunStatus::Succeeded : EStateTreeRunStatus::Running;
	}
	if (bMoveFailed) return Enemy->GetCombatBehaviorComponent()->CanRetryMovement() ? EStateTreeRunStatus::Failed : EStateTreeRunStatus::Running;
	if (Now >= EndAt) return EStateTreeRunStatus::Succeeded;
	if (Tactic == EADEnemyTactic::Approach)
	{
		if (ToTarget.Size2D() <= Config->ApproachDistance + 20.f && Controller->HasAttackLineOfSight()) return EStateTreeRunStatus::Succeeded;
		if (Enemy->GetCombatBehaviorComponent()->CanRetryMovement()
			&& (Controller->GetMoveStatus() != EPathFollowingStatus::Moving || FVector::DistSquared2D(LastTargetLocation, Controller->GetCombatTarget()->GetActorLocation()) > FMath::Square(100.f)))
			bMoveFailed = !RequestMove(Controller, Enemy, false);
	}
	return EStateTreeRunStatus::Running;
}
EStateTreeRunStatus UADStateTreeTask_EnemyTactics::Tick(FStateTreeExecutionContext& Context, float DeltaTime)
{
	Super::Tick(Context, DeltaTime);
	if (Tactic == EADEnemyTactic::SelectAttack) return EStateTreeRunStatus::Running;
	return Update(Context);
}
void UADStateTreeTask_EnemyTactics::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition)
{
	if (auto* Controller = Resolve(Context))
		if (auto* Path = Controller->GetPathFollowingComponent(); Path && MoveRequest.IsValid() && Path->GetCurrentRequestId() == MoveRequest)
			Path->AbortMove(*this, FPathFollowingResultFlags::OwnerFinished, MoveRequest);
	MoveRequest = FAIRequestID::InvalidRequest;
	Super::ExitState(Context, Transition);
}
