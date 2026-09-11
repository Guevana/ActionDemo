#pragma once
#include "CoreMinimal.h"
#include "Blueprint/StateTreeTaskBlueprintBase.h"
#include "AITypes.h"
#include "GameplayTagContainer.h"
#include "ADStateTreeTask_EnemyTactics.generated.h"

class AADEnemyCharacter;
class AADEnemyAIController;

UENUM()
enum class EADEnemyTactic : uint8 { SelectAttack, Approach, Reposition, FaceTarget };

/** 只执行当前 StateTree 状态声明的意图；选择输出绑定到后续攻击任务。 */
UCLASS(EditInlineNew)
class ACTIONDEMO_API UADStateTreeTask_EnemyTactics : public UStateTreeTaskBlueprintBase
{
	GENERATED_BODY()
public:
	UADStateTreeTask_EnemyTactics(const FObjectInitializer& Initializer);
	UPROPERTY(EditAnywhere, Category="Parameter") EADEnemyTactic Tactic = EADEnemyTactic::SelectAttack;
	UPROPERTY(EditAnywhere, Category="Output") FGameplayTag SelectedAction;
	UPROPERTY(EditAnywhere, Category="Input", meta=(Optional)) FGameplayTag ActionToFace;
protected:
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, float DeltaTime) override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) override;
private:
	AADEnemyAIController* Resolve(FStateTreeExecutionContext& Context) const;
	EStateTreeRunStatus Update(FStateTreeExecutionContext& Context);
	bool RequestMove(AADEnemyAIController* Controller, AADEnemyCharacter* Enemy, bool bReposition, const FVector& TargetLocation);
	FAIRequestID MoveRequest;
	FVector LastTargetLocation = FVector::ZeroVector;
	double LastClock = 0.;
	double EndAt = 0.;
	bool bMoveFailed = false;
};
