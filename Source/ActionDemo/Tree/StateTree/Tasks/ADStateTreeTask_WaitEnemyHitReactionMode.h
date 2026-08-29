#pragma once

#include "CoreMinimal.h"
#include "Blueprint/StateTreeTaskBlueprintBase.h"
#include "Character/Enemy/ADEnemyHitReactionTypes.h"
#include "ADStateTreeTask_WaitEnemyHitReactionMode.generated.h"

/** 仅等待组件宏观模式结束；不持有 Montage，也不推进内部步骤。 */
UCLASS(Blueprintable, EditInlineNew)
class ACTIONDEMO_API UADStateTreeTask_WaitEnemyHitReactionMode : public UStateTreeTaskBlueprintBase
{
	GENERATED_BODY()

public:
	UADStateTreeTask_WaitEnemyHitReactionMode(const FObjectInitializer& ObjectInitializer);
	void Configure(EADEnemyHitReactionMode InExpectedMode) { ExpectedMode = InExpectedMode; }

protected:
	virtual EStateTreeRunStatus EnterState(
		FStateTreeExecutionContext& Context,
		const FStateTreeTransitionResult& Transition) override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, float DeltaTime) override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|StateTree|HitReaction")
	EADEnemyHitReactionMode ExpectedMode = EADEnemyHitReactionMode::Ground;
};
