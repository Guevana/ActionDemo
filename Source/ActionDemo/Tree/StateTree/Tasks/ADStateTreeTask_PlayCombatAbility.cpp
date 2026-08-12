#include "Tree/StateTree/Tasks/ADStateTreeTask_PlayCombatAbility.h"
#include "Core/ADLog.h"

#include "Character/Base/ADCharacterBase.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Tree/StateTree/ADStateTreeContextHelpers.h"
#include "StateTreeExecutionContext.h"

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

	AADCharacterBase* Character = ADStateTreeContextHelpers::ResolveCharacter(GetOwnerActor(Context));
	if (Character == nullptr || Character->GetCombatComponent() == nullptr)
	{
		return EStateTreeRunStatus::Failed;
	}

	if (Character->IsDead() || Character->IsHitReacting())
	{
		return EStateTreeRunStatus::Failed;
	}

	if (!ActionTag.IsValid())
	{
		return EStateTreeRunStatus::Failed;
	}

	UADCombatComponent* CombatComponent = Character->GetCombatComponent();
	if (!CombatComponent->TryExecuteCombatAbility(ActionTag, ConsumedInputTag))
	{
		return EStateTreeRunStatus::Failed;
	}

	const FADCombatSnapshot CombatSnapshot = CombatComponent->GetCombatSnapshot();
	if (!CombatSnapshot.CurrentActionTag.MatchesTagExact(ActionTag))
	{
		return EStateTreeRunStatus::Failed;
	}

	TrackedActionTag = CombatSnapshot.CurrentActionTag;
	TrackedActionSerial = CombatSnapshot.CurrentActionSerial;

	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus UADStateTreeTask_PlayCombatAbility::Tick(FStateTreeExecutionContext& Context, const float DeltaTime)
{
	Super::Tick(Context, DeltaTime);

	const AADCharacterBase* Character = ADStateTreeContextHelpers::ResolveCharacter(GetOwnerActor(Context));
	if (Character == nullptr || Character->GetCombatComponent() == nullptr)
	{
		return EStateTreeRunStatus::Failed;
	}

	const FADCombatSnapshot CombatSnapshot = Character->GetCombatComponent()->GetCombatSnapshot();
	if (!TrackedActionTag.IsValid() || TrackedActionSerial == INDEX_NONE)
	{
		return EStateTreeRunStatus::Failed;
	}

	if (CombatSnapshot.MatchesActiveAction(TrackedActionTag, TrackedActionSerial))
	{
		return EStateTreeRunStatus::Running;
	}

	if (CombatSnapshot.MatchesLastCompletedAction(TrackedActionTag, TrackedActionSerial))
	{
		return EStateTreeRunStatus::Succeeded;
	}

	if (CombatSnapshot.bHasActiveAction)
	{
		return EStateTreeRunStatus::Succeeded;
	}

	return EStateTreeRunStatus::Failed;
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
			TEXT("[ActionDemo] PlayCombatAbility Task failed. Owner=%s ActionTag=%s"),
			*GetNameSafe(OwnerActor),
			*ActionTag.ToString());
	}
	
	TrackedActionSerial = INDEX_NONE;
	TrackedActionTag = FGameplayTag();
}
