#pragma once

#include "CoreMinimal.h"
#include "Blueprint/StateTreeConditionBlueprintBase.h"
#include "Character/Enemy/ADEnemyHitReactionTypes.h"
#include "ADStateTreeCondition_EnemyHitReactionRequest.generated.h"

/** 直接读取受击组件收件箱，供 HitReaction 子树抢占和重入。 */
UCLASS(Blueprintable, EditInlineNew)
class ACTIONDEMO_API UADStateTreeCondition_EnemyHitReactionRequest : public UStateTreeConditionBlueprintBase
{
	GENERATED_BODY()

public:
	void Configure(const EADEnemyHitReactionRequestType InExpectedRequest) { ExpectedRequest = InExpectedRequest; }

protected:
	virtual bool TestCondition(FStateTreeExecutionContext& Context) const override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|StateTree|HitReaction")
	EADEnemyHitReactionRequestType ExpectedRequest = EADEnemyHitReactionRequestType::None;
};
