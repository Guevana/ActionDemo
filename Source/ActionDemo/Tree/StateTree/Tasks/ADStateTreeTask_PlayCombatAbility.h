#pragma once

#include "CoreMinimal.h"
#include "Blueprint/StateTreeTaskBlueprintBase.h"
#include "GameplayTagContainer.h"
#include "ADStateTreeTask_PlayCombatAbility.generated.h"

/**
 * StateTree 攻击执行任务。
 * 在进入状态时按动作标签激活已授予 Ability，并在动作完成后向 StateTree 返回成功。
 */
UCLASS(Blueprintable, EditInlineNew)
class ACTIONDEMO_API UADStateTreeTask_PlayCombatAbility : public UStateTreeTaskBlueprintBase
{
	GENERATED_BODY()

public:
	UADStateTreeTask_PlayCombatAbility(const FObjectInitializer& ObjectInitializer);

protected:
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) override;

	EStateTreeRunStatus FailWithReason(FStateTreeExecutionContext& Context, FString&& Reason);
	void TraceRuntimeDiagnostic(FStateTreeExecutionContext& Context, const FString& Diagnostic);

	/** 当前状态需要激活的动作标签；对应 UADGameplayAbility::AbilityTag。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|StateTree")
	FGameplayTag ActionTag;

	/** 进入状态时需要消费的输入标签。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|StateTree")
	FGameplayTag ConsumedInputTag;

	/** 本 StateTree 任务正在跟踪的动作实例编号。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|StateTree")
	int32 TrackedActionSerial = INDEX_NONE;

	/** 本 StateTree 任务正在跟踪的动作标签。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|StateTree")
	FGameplayTag TrackedActionTag;

	/** 最近一次导致任务失败的完整原因；任务 Trace 快照也会记录该字段。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ActionDemo|StateTree|Debug")
	FString FailureReason;

	/** 当前攻击异步运行阶段最近一次诊断（例如 Montage 缺少完成通知）。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ActionDemo|StateTree|Debug")
	FString RuntimeDiagnostic;
};
