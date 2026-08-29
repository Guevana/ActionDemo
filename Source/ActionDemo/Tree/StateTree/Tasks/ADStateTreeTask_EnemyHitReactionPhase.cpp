#include "Tree/StateTree/Tasks/ADStateTreeTask_EnemyHitReactionPhase.h"

#include "Character/Enemy/ADEnemyCharacter.h"
#include "Components/Combat/ADEnemyHitReactionComponent.h"
#include "Core/ADLog.h"
#include "StateTreeExecutionContext.h"
#include "Tree/StateTree/ADStateTreeContextHelpers.h"

UADStateTreeTask_EnemyHitReactionPhase::UADStateTreeTask_EnemyHitReactionPhase(
	const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bShouldCallTick = true;
}

void UADStateTreeTask_EnemyHitReactionPhase::Configure(
	const EADEnemyHitReactionRequestType InRequest,
	const EADEnemyHitReactionPhase InPhase,
	const EADEnemyHitReactionTaskCompletion InCompletion,
	const EADEnemyHitReactionAnimationSignal InSignal,
	const bool bInUseReactionMontageSection,
	const bool bInClearOnCompletion)
{
	RequestToClaim = InRequest;
	PhaseToEnter = InPhase;
	Completion = InCompletion;
	ExpectedAnimationSignal = InSignal;
	bUseReactionMontageSection = bInUseReactionMontageSection;
	bClearReactionOnCompletion = bInClearOnCompletion;
}

EStateTreeRunStatus UADStateTreeTask_EnemyHitReactionPhase::EnterState(
	FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& Transition)
{
	Super::EnterState(Context, Transition);
	bCompletedNormally = false;
	bLoggedStrictAnimationError = false;
	ActiveReactionSerial = 0;
	ActiveAirCycleSerial = 0;
	ActiveSection = NAME_None;
	ActiveComponent.Reset();

	UADEnemyHitReactionComponent* Component = ResolveReactionComponent(Context);
	if (Component == nullptr)
	{
		return EStateTreeRunStatus::Failed;
	}
	ActiveComponent = Component;

	const bool bClaimingNewRequest = RequestToClaim != EADEnemyHitReactionRequestType::None;
	if (bClaimingNewRequest)
	{
		if (!Component->ClaimPendingRequest(RequestToClaim, ActiveReactionSerial))
		{
			return EStateTreeRunStatus::Failed;
		}
	}
	else
	{
		ActiveReactionSerial = Component->GetReactionSnapshot().ActiveReactionSerial;
	}
	if (!ActivatePhase(*Component, bClaimingNewRequest, Context))
	{
		return EStateTreeRunStatus::Failed;
	}
	if (Completion == EADEnemyHitReactionTaskCompletion::Immediate)
	{
		bCompletedNormally = true;
		return EStateTreeRunStatus::Succeeded;
	}
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus UADStateTreeTask_EnemyHitReactionPhase::Tick(
	FStateTreeExecutionContext& Context,
	const float DeltaTime)
{
	Super::Tick(Context, DeltaTime);
	UADEnemyHitReactionComponent* Component = ActiveComponent.Get();
	if (Component == nullptr)
	{
		return EStateTreeRunStatus::Failed;
	}
	// 当前 Schema 不开放 Transition Reactivation。相同类型的新请求必须由活动 Task
	// 在 Transition 评估前消费，才能可靠地创建新 Montage Instance 并从 Section 起点重播。
	if (RestartForMatchingPendingRequest(*Component, Context))
	{
		return EStateTreeRunStatus::Running;
	}
	if (Component->GetReactionSnapshot().ActiveReactionSerial != ActiveReactionSerial)
	{
		return EStateTreeRunStatus::Failed;
	}

	if (Completion == EADEnemyHitReactionTaskCompletion::AnimationSignal
		&& !ActiveSection.IsNone()
		&& Component->HasReactionMontageSectionReachedEnd(ActiveSection, ActiveReactionSerial)
		&& !Component->HasMatchingAnimationSignal(ActiveReactionSerial, ExpectedAnimationSignal))
	{
		LogStrictAnimationErrorOnce(TEXT("Montage Section reached its end before matching notify"), Context);
	}

	if (!IsCompletionSatisfied(*Component))
	{
		return EStateTreeRunStatus::Running;
	}
	bCompletedNormally = true;
	if (bClearReactionOnCompletion)
	{
		Component->ClearPhase(ActiveReactionSerial);
	}
	return EStateTreeRunStatus::Succeeded;
}

void UADStateTreeTask_EnemyHitReactionPhase::ExitState(
	FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& Transition)
{
	Super::ExitState(Context, Transition);
	if (UADEnemyHitReactionComponent* Component = ActiveComponent.Get())
	{
		Component->ClearAnimationExpectation(ActiveReactionSerial);
		const int32 CurrentReactionSerial = Component->GetReactionSnapshot().ActiveReactionSerial;
		const bool bContinuingSameReaction = ActiveReactionSerial > 0
			&& CurrentReactionSerial == ActiveReactionSerial;
		// Downed 的起身等待由父状态延迟 Transition 完成，Task 本身保持 Running。
		// 同一 Serial 的阶段切换必须保留 Montage Session；新请求会在下个 Task Claim 时显式替换实例。
		if (!bCompletedNormally && !bContinuingSameReaction && ActiveReactionSerial > 0)
		{
			Component->StopReactionMontageSession(InterruptedBlendOutTime);
		}
	}
	ActiveComponent.Reset();
	ActiveSection = NAME_None;
}

bool UADStateTreeTask_EnemyHitReactionPhase::ActivatePhase(
	UADEnemyHitReactionComponent& Component,
	const bool bForceNewMontageInstance,
	FStateTreeExecutionContext& Context)
{
	if (!Component.EnterPhase(PhaseToEnter, ActiveReactionSerial))
	{
		return false;
	}

	// Falling 的垂直速度由 CharacterMovement 提供，进入阶段时不能再次清零。
	if (PhaseToEnter != EADEnemyHitReactionPhase::Falling)
	{
		Component.StopCombatAndMovement();
	}
	switch (PhaseToEnter)
	{
	case EADEnemyHitReactionPhase::Airborne:
		Component.ApplyActiveLaunch();
		break;
	case EADEnemyHitReactionPhase::AirHit:
	case EADEnemyHitReactionPhase::AirSuspended:
		Component.HoldInAir();
		break;
	case EADEnemyHitReactionPhase::Falling:
		Component.RestoreFalling();
		break;
	default:
		break;
	}
	ActiveAirCycleSerial = Component.GetReactionSnapshot().AirCycleSerial;

	if (bUseReactionMontageSection)
	{
		ActiveSection = Component.GetSectionForPhase(PhaseToEnter);
		if (ActiveSection.IsNone()
			|| !Component.BeginReactionMontageSection(
				ActiveSection, ActiveReactionSerial, bForceNewMontageInstance))
		{
			LogStrictAnimationErrorOnce(TEXT("could not enter configured Montage Section"), Context);
			return true;
		}
		if (Completion == EADEnemyHitReactionTaskCompletion::AnimationSignal
			&& !Component.RegisterExpectedAnimationSignal(
				ActiveSection, ActiveReactionSerial, ExpectedAnimationSignal))
		{
			LogStrictAnimationErrorOnce(TEXT("could not register Section notify expectation"), Context);
		}
	}
	return true;
}

bool UADStateTreeTask_EnemyHitReactionPhase::RestartForMatchingPendingRequest(
	UADEnemyHitReactionComponent& Component,
	FStateTreeExecutionContext& Context)
{
	const FADEnemyHitReactionSnapshot Snapshot = Component.GetReactionSnapshot();
	if (RequestToClaim == EADEnemyHitReactionRequestType::None
		|| Snapshot.PendingRequestType != RequestToClaim
		|| Snapshot.PendingRequestSerial <= ActiveReactionSerial)
	{
		return false;
	}

	int32 NewReactionSerial = 0;
	if (!Component.ClaimPendingRequest(RequestToClaim, NewReactionSerial))
	{
		return false;
	}

	ActiveReactionSerial = NewReactionSerial;
	bCompletedNormally = false;
	bLoggedStrictAnimationError = false;
	ActiveSection = NAME_None;
	ActivatePhase(Component, true, Context);
	UE_LOG(LogActionDemo, Verbose,
		TEXT("[ActionDemo] Restarted enemy reaction from matching pending request. Owner=%s Request=%d Phase=%d Serial=%d"),
		*GetNameSafe(GetOwnerActor(Context)), static_cast<int32>(RequestToClaim), static_cast<int32>(PhaseToEnter),
		ActiveReactionSerial);
	return true;
}

UADEnemyHitReactionComponent* UADStateTreeTask_EnemyHitReactionPhase::ResolveReactionComponent(
	FStateTreeExecutionContext& Context) const
{
	const AADEnemyCharacter* Enemy = Cast<AADEnemyCharacter>(
		ADStateTreeContextHelpers::ResolveCharacter(GetOwnerActor(Context)));
	return Enemy != nullptr ? Enemy->GetEnemyHitReactionComponent() : nullptr;
}

bool UADStateTreeTask_EnemyHitReactionPhase::IsCompletionSatisfied(
	const UADEnemyHitReactionComponent& Component) const
{
	switch (Completion)
	{
	case EADEnemyHitReactionTaskCompletion::AnimationSignal:
		return Component.HasMatchingAnimationSignal(ActiveReactionSerial, ExpectedAnimationSignal);
	case EADEnemyHitReactionTaskCompletion::ReachedFalling:
		return Component.HasReachedFalling(ActiveAirCycleSerial);
	case EADEnemyHitReactionTaskCompletion::Landed:
		return Component.HasLanded(ActiveAirCycleSerial);
	case EADEnemyHitReactionTaskCompletion::Immediate:
		return true;
	default:
		return false;
	}
}

void UADStateTreeTask_EnemyHitReactionPhase::LogStrictAnimationErrorOnce(
	const TCHAR* Reason,
	FStateTreeExecutionContext& Context)
{
	if (bLoggedStrictAnimationError)
	{
		return;
	}
	bLoggedStrictAnimationError = true;
	UE_LOG(LogActionDemo, Error,
		TEXT("[ActionDemo] Enemy reaction is held by strict Section/notify contract. Owner=%s Phase=%d Section=%s Serial=%d Reason=%s"),
		*GetNameSafe(GetOwnerActor(Context)), static_cast<int32>(PhaseToEnter), *ActiveSection.ToString(),
		ActiveReactionSerial, Reason);
}
