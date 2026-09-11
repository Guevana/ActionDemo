#pragma once
#include "CoreMinimal.h"
#include "Blueprint/StateTreeConditionBlueprintBase.h"
#include "ADStateTreeCondition_EnemyTactics.generated.h"

UENUM()
enum class EADEnemyTacticCondition : uint8 { Dead, HitReacting, HasTarget, NeedsApproach, TooClose, NoTarget };

UCLASS(EditInlineNew)
class ACTIONDEMO_API UADStateTreeCondition_EnemyTactics : public UStateTreeConditionBlueprintBase
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, Category="Condition") EADEnemyTacticCondition Condition = EADEnemyTacticCondition::HasTarget;
protected:
	virtual bool TestCondition(FStateTreeExecutionContext& Context) const override;
};
