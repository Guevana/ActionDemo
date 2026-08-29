#pragma once

#include "CoreMinimal.h"
#include "Blueprint/StateTreeTaskBlueprintBase.h"
#include "Character/Enemy/ADEnemyHitReactionTypes.h"
#include "ADStateTreeTask_EnemyHitReactionPhase.generated.h"

class UADEnemyHitReactionComponent;

/** StateTree 受击阶段执行器：Claim 请求、写阶段、执行副作用，并严格等待物理事实或动画通知。 */
UCLASS(Blueprintable, EditInlineNew)
class ACTIONDEMO_API UADStateTreeTask_EnemyHitReactionPhase : public UStateTreeTaskBlueprintBase
{
	GENERATED_BODY()

public:
	UADStateTreeTask_EnemyHitReactionPhase(const FObjectInitializer& ObjectInitializer);
	void Configure(
		EADEnemyHitReactionRequestType InRequest,
		EADEnemyHitReactionPhase InPhase,
		EADEnemyHitReactionTaskCompletion InCompletion,
		EADEnemyHitReactionAnimationSignal InSignal = EADEnemyHitReactionAnimationSignal::None,
		bool bInUseReactionMontageSection = false,
		bool bInClearOnCompletion = false);

protected:
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, float DeltaTime) override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|StateTree")
	EADEnemyHitReactionRequestType RequestToClaim = EADEnemyHitReactionRequestType::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|StateTree")
	EADEnemyHitReactionPhase PhaseToEnter = EADEnemyHitReactionPhase::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|StateTree")
	EADEnemyHitReactionTaskCompletion Completion = EADEnemyHitReactionTaskCompletion::Never;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|StateTree")
	EADEnemyHitReactionAnimationSignal ExpectedAnimationSignal = EADEnemyHitReactionAnimationSignal::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|StateTree")
	bool bUseReactionMontageSection = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|StateTree")
	bool bClearReactionOnCompletion = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|StateTree", meta = (ClampMin = "0.0"))
	float InterruptedBlendOutTime = 0.05f;

private:
	UADEnemyHitReactionComponent* ResolveReactionComponent(FStateTreeExecutionContext& Context) const;
	bool ActivatePhase(
		UADEnemyHitReactionComponent& Component,
		bool bForceNewMontageInstance,
		FStateTreeExecutionContext& Context);
	bool RestartForMatchingPendingRequest(
		UADEnemyHitReactionComponent& Component,
		FStateTreeExecutionContext& Context);
	bool IsCompletionSatisfied(const UADEnemyHitReactionComponent& Component) const;
	void LogStrictAnimationErrorOnce(const TCHAR* Reason, FStateTreeExecutionContext& Context);

	TWeakObjectPtr<UADEnemyHitReactionComponent> ActiveComponent;
	FName ActiveSection = NAME_None;
	int32 ActiveReactionSerial = 0;
	int32 ActiveAirCycleSerial = 0;
	bool bCompletedNormally = false;
	bool bLoggedStrictAnimationError = false;
};
