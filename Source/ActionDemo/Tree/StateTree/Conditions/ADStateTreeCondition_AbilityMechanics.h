#pragma once
#include "CoreMinimal.h"
#include "Blueprint/StateTreeConditionBlueprintBase.h"
#include "ADStateTreeCondition_AbilityMechanics.generated.h"
class UADGameplayAbility;

/** 只读 GA 的机制条件，StateTree 不复制资源阈值。 */
UCLASS(EditInlineNew)
class ACTIONDEMO_API UADStateTreeCondition_AbilityMechanics : public UStateTreeConditionBlueprintBase
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, Category="Condition") TSubclassOf<UADGameplayAbility> AbilityClass;
protected:
	virtual bool TestCondition(FStateTreeExecutionContext& Context) const override;
};
