#pragma once

#include "CoreMinimal.h"
#include "Blueprint/StateTreeConditionBlueprintBase.h"
#include "Character/Enemy/ADEnemyHitReactionTypes.h"
#include "ADStateTreeCondition_EnemyHitReactionMode.generated.h"

/** 按组件的 Air/Ground 宏观模式选择 StateTree 反应分支。 */
UCLASS(Blueprintable, EditInlineNew)
class ACTIONDEMO_API UADStateTreeCondition_EnemyHitReactionMode : public UStateTreeConditionBlueprintBase
{
	GENERATED_BODY()

public:
	void Configure(EADEnemyHitReactionMode InExpectedMode) { ExpectedMode = InExpectedMode; }

protected:
	virtual bool TestCondition(FStateTreeExecutionContext& Context) const override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|StateTree|HitReaction")
	EADEnemyHitReactionMode ExpectedMode = EADEnemyHitReactionMode::Ground;
};
