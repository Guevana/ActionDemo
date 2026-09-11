#include "Tree/StateTree/Tasks/ADStateTreeTask_PlayCombatAbility.h"
#include "Core/ADLog.h"

#include "AbilitySystem/ADAbilitySystemComponent.h"
#include "Character/Base/ADCharacterBase.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Tree/StateTree/ADStateTreeContextHelpers.h"
#include "StateTreeExecutionContext.h"
#include "StateTreeNodeBase.h"
#include "Character/Enemy/ADEnemyCharacter.h"
#include "Components/Combat/ADEnemyCombatBehaviorComponent.h"

UADStateTreeTask_PlayCombatAbility::UADStateTreeTask_PlayCombatAbility(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bShouldCallTick = true;
}

EStateTreeRunStatus UADStateTreeTask_PlayCombatAbility::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition)
{
	Super::EnterState(Context, Transition);
	TrackedActionSerial = INDEX_NONE;
	TrackedActionTag = FGameplayTag();
	FailureReason.Reset();
	RuntimeDiagnostic.Reset();
	RemainingPostCompletionWait = 0.0f;
	bWaitingAfterCompletion = false;

	AADCharacterBase* Character = ADStateTreeContextHelpers::ResolveCharacter(GetOwnerActor(Context));
	if (Character == nullptr || Character->GetCombatComponent() == nullptr)
	{
		return FailWithReason(Context, FString::Printf(
			TEXT("Cannot resolve combat owner. Owner=%s Character=%s CombatComponent=%s"),
			*GetNameSafe(GetOwnerActor(Context)), Character != nullptr ? TEXT("valid") : TEXT("null"),
			Character != nullptr && Character->GetCombatComponent() != nullptr ? TEXT("valid") : TEXT("null")));
	}

	if (Character->IsDead() || Character->IsHitReacting())
	{
		return FailWithReason(Context, FString::Printf(
			TEXT("Character cannot start combat task. Dead=%s HitReacting=%s"),
			Character->IsDead() ? TEXT("true") : TEXT("false"), Character->IsHitReacting() ? TEXT("true") : TEXT("false")));
	}

	if (!ActionTag.IsValid())
	{
		return FailWithReason(Context, TEXT("Configured ActionTag is invalid."));
	}

	UADCombatComponent* CombatComponent = Character->GetCombatComponent();
	const FADCombatAbilityExecutionResult ExecutionResult = CombatComponent->TryExecuteCombatAbilityDetailed(ActionTag, ConsumedInputTag);
	if (!ExecutionResult.bSucceeded)
	{
		return FailWithReason(Context, ExecutionResult.ToDebugString());
	}

	const FADCombatSnapshot CombatSnapshot = CombatComponent->GetCombatSnapshot();
	if (!CombatSnapshot.CurrentActionTag.MatchesTagExact(ActionTag))
	{
		return FailWithReason(Context, FString::Printf(
			TEXT("Action activation returned success but no matching Combat context was registered. Requested=%s Current=%s CurrentSerial=%d HasActiveAction=%s"),
			*ActionTag.ToString(), *CombatSnapshot.CurrentActionTag.ToString(), CombatSnapshot.CurrentActionSerial,
			CombatSnapshot.bHasActiveAction ? TEXT("true") : TEXT("false")));
	}

	TrackedActionTag = CombatSnapshot.CurrentActionTag;
	TrackedActionSerial = CombatSnapshot.CurrentActionSerial;
	if (auto* Enemy = Cast<AADEnemyCharacter>(Character))
		Enemy->GetCombatBehaviorComponent()->RecordStarted(TrackedActionTag, TrackedActionSerial);
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus UADStateTreeTask_PlayCombatAbility::Tick(FStateTreeExecutionContext& Context, const float DeltaTime)
{
	Super::Tick(Context, DeltaTime);

	const AADCharacterBase* Character = ADStateTreeContextHelpers::ResolveCharacter(GetOwnerActor(Context));
	if (Character == nullptr || Character->GetCombatComponent() == nullptr)
	{
		return FailWithReason(Context, FString::Printf(
			TEXT("Lost combat owner while tracking Action=%s Serial=%d."), *TrackedActionTag.ToString(), TrackedActionSerial));
	}

	const FADCombatSnapshot CombatSnapshot = Character->GetCombatComponent()->GetCombatSnapshot();
	if (!TrackedActionTag.IsValid() || TrackedActionSerial == INDEX_NONE)
	{
		return FailWithReason(Context, TEXT("Task has invalid tracked action context."));
	}

	if (CombatSnapshot.MatchesActiveAction(TrackedActionTag, TrackedActionSerial))
	{
		if (const UADAbilitySystemComponent* ASC = Character->GetADAbilitySystemComponent())
		{
			const FString CurrentDiagnostic = ASC->GetAttackRuntimeDiagnosticByActionTag(TrackedActionTag);
			if (!CurrentDiagnostic.IsEmpty() && CurrentDiagnostic != RuntimeDiagnostic)
			{
				TraceRuntimeDiagnostic(Context, CurrentDiagnostic);
			}
		}
		return EStateTreeRunStatus::Running;
	}

	if (CombatSnapshot.MatchesLastCompletedAction(TrackedActionTag, TrackedActionSerial))
	{
		if (!bWaitingAfterCompletion)
		{
			const float WaitVariance = FMath::Max(0.0f, PostCompletionWaitRandomVariance);
			RemainingPostCompletionWait = FMath::Max(
				0.0f,
				PostCompletionWaitDuration + FMath::FRandRange(-WaitVariance, WaitVariance));
			bWaitingAfterCompletion = true;
		}

		RemainingPostCompletionWait -= DeltaTime;
		return RemainingPostCompletionWait > 0.0f
			? EStateTreeRunStatus::Running
			: EStateTreeRunStatus::Succeeded;
	}

	if (CombatSnapshot.bHasActiveAction)
	{
		return EStateTreeRunStatus::Succeeded;
	}

	FString EndDiagnostic;
	if (const UADAbilitySystemComponent* ASC = Character->GetADAbilitySystemComponent())
	{
		EndDiagnostic = ASC->GetAttackRuntimeDiagnosticByActionTag(TrackedActionTag);
	}
	return FailWithReason(Context, FString::Printf(
		TEXT("Tracked action ended without a matching completion context. Action=%s Serial=%d LastCompleted=%s:%d RuntimeDiagnostic=[%s]"),
		*TrackedActionTag.ToString(), TrackedActionSerial,
		*CombatSnapshot.LastCompletedActionTag.ToString(), CombatSnapshot.LastCompletedActionSerial, *EndDiagnostic));
}

EStateTreeRunStatus UADStateTreeTask_PlayCombatAbility::FailWithReason(FStateTreeExecutionContext& Context, FString&& Reason)
{
	FailureReason = MoveTemp(Reason);
	// 由引擎随后发出的 OnEntered/OnTaskCompleted Task Event 消费，文本会直接成为 Rewind Debugger 栈中的节点调试消息。
	SET_NODE_CUSTOM_TRACE_TEXT(Context, Append, TEXT("FailureReason: %s"), *FailureReason);
	return EStateTreeRunStatus::Failed;
}

void UADStateTreeTask_PlayCombatAbility::TraceRuntimeDiagnostic(FStateTreeExecutionContext& Context, const FString& Diagnostic)
{
	RuntimeDiagnostic = Diagnostic;
	// Running Task 每 Tick 都有原生 OnTicked Trace；只在诊断变化时附加自定义文本，避免刷屏。
	SET_NODE_CUSTOM_TRACE_TEXT(Context, Append, TEXT("RuntimeDiagnostic: %s"), *RuntimeDiagnostic);
	UE_LOG(LogActionDemo, Error,
		TEXT("[ActionDemo] PlayCombatAbility runtime diagnostic. Owner=%s Action=%s Serial=%d Reason=%s"),
		*GetNameSafe(GetOwnerActor(Context)), *TrackedActionTag.ToString(), TrackedActionSerial, *RuntimeDiagnostic);
}

void UADStateTreeTask_PlayCombatAbility::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition)
{
	Super::ExitState(Context, Transition);
	
	if (RunStatus == EStateTreeRunStatus::Failed)
	{
		const AActor* OwnerActor = GetOwnerActor(Context);

		UE_LOG(
			LogActionDemo,
			Warning,
			TEXT("[ActionDemo] PlayCombatAbility Task failed. Owner=%s ActionTag=%s InputTag=%s TrackedSerial=%d Reason=%s"),
			*GetNameSafe(OwnerActor),
			*ActionTag.ToString(),
			*ConsumedInputTag.ToString(),
			TrackedActionSerial,
			*FailureReason);
	}
	
	TrackedActionSerial = INDEX_NONE;
	TrackedActionTag = FGameplayTag();
	RemainingPostCompletionWait = 0.0f;
	bWaitingAfterCompletion = false;
}
