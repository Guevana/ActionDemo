#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/ADAbilityMechanicTypes.h"
#include "AbilitySystem/Abilities/ADGameplayAbility.h"
#include "GameplayTagContainer.h"
#include "Templates/SubclassOf.h"
#include "ADCombatCancelTypes.generated.h"

UENUM(BlueprintType)
enum class EADCancelFailureReason : uint8
{
	None,
	NoActiveAction,
	NoCurrentActionData,
	NoMatchingRule,
	MechanicConditionsNotMet,
	WindowNotOpen,
	OutsideActionTimeRange
};

/**
 * 单条动作取消规则。
 * 配在当前动作的 ActionData 上，描述哪些输入/Ability 可以在什么窗口取消当前动作。
 * InputTag、TargetAbilityTag、TargetAbilityClass 至少填写一项；填写多项时需要全部匹配。
 */
USTRUCT(BlueprintType)
struct FADCombatCancelRule
{
	GENERATED_BODY()

	ACTIONDEMO_API FADCombatCancelRule();

	/** 匹配的输入标签；为空时不按输入匹配。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Combat|Cancel")
	FGameplayTag InputTag;

	/** 匹配的目标 Ability 标签；为空时不按 AbilityTag 匹配。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Combat|Cancel")
	FGameplayTag TargetAbilityTag;

	/** 匹配的目标 Ability 类；为空时不按类匹配。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Combat|Cancel")
	TSubclassOf<UADGameplayAbility> TargetAbilityClass;

	/** 当前动作所有者必须满足的机制条件；为空时不增加限制。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Combat|Cancel")
	FADAbilityConditionSet OwnerConditions;

	/** 是否需要指定窗口开启。关闭后表示只要匹配规则即可取消。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Combat|Cancel")
	bool bRequiresWindow = true;

	/** 需要开启的窗口标签。默认 Window.Combo，用于连段衔接。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Combat|Cancel", meta = (EditCondition = "bRequiresWindow"))
	FGameplayTag RequiredWindowTag;

	/** 允许取消的最早动作时间。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Combat|Cancel", meta = (ClampMin = "0.0"))
	float MinActionElapsedTime = 0.0f;

	/** 允许取消的最晚动作时间；小于 0 表示不限制。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Combat|Cancel")
	float MaxActionElapsedTime = -1.0f;

	/** 高优先级输入是否可以绕过窗口要求。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Combat|Cancel", meta = (EditCondition = "bRequiresWindow"))
	bool bAllowHighPriorityBypassWindow = false;

	/** 取消当前 Montage 时覆盖 ActionData 的淡出时间；小于 0 使用当前动作默认值。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Combat|Cancel")
	float OverrideCancelMontageBlendOutTime = -1.0f;
};

USTRUCT(BlueprintType)
struct FADCombatCancelRequest
{
	GENERATED_BODY()

	/** 本次取消来源输入。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Combat|Cancel")
	FGameplayTag InputTag;

	/** 即将激活的 Ability 标签。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Combat|Cancel")
	FGameplayTag TargetAbilityTag;

	/** 即将激活的 Ability 类。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Combat|Cancel")
	TSubclassOf<UADGameplayAbility> TargetAbilityClass;

	/** 高优先级输入可在规则允许时绕过窗口。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Combat|Cancel")
	bool bHighPriority = false;

	/** 受击、死亡等硬中断使用，跳过普通取消规则。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Combat|Cancel")
	bool bForceCancel = false;
};

USTRUCT(BlueprintType)
struct FADCombatCancelDecision
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Combat|Cancel")
	bool bCanActivateTarget = false;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Combat|Cancel")
	bool bShouldCancelCurrentAction = false;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Combat|Cancel")
	EADCancelFailureReason FailureReason = EADCancelFailureReason::None;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Combat|Cancel")
	FADCombatCancelRule MatchedRule;
};

/**
 * 供 StateTree、命中检测和调试读取的战斗运行态快照。
 * 消费者不得直接读取 UADCombatComponent 的内部字段；同一帧内的判断应使用同一份快照。
 */
USTRUCT(BlueprintType)
struct FADCombatSnapshot
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Combat")
	FGameplayTag CurrentActionTag;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Combat")
	int32 CurrentActionSerial = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Combat")
	TSubclassOf<UGameplayAbility> CurrentActionAbilityClass;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Combat")
	FGameplayTag LastCompletedActionTag;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Combat")
	int32 LastCompletedActionSerial = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Combat")
	TSubclassOf<UGameplayAbility> LastCompletedActionAbilityClass;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Combat")
	FGameplayTagContainer ActiveCancelWindowTags;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Combat")
	float ActionElapsedTime = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Combat")
	bool bHasActiveAction = false;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Combat")
	bool bInComboWindow = false;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Combat")
	bool bInActionCancelWindow = false;

	bool MatchesActiveAction(const FGameplayTag& ActionTag, int32 ActionSerial) const;
	bool MatchesLastCompletedAction(const FGameplayTag& ActionTag, int32 ActionSerial) const;
	bool IsCancelWindowActive(const FGameplayTag& WindowTag) const;
};

/**
 * 取消解析所需的不可变输入。规则从当前 ActionData 复制进来，解析器不接触 World、组件或资产 UObject。
 */
struct FADCombatCancelRuleEvaluation
{
	FADCombatCancelRule Rule;
	bool bOwnerConditionsSatisfied = true;
};

struct FADCombatCancelEvaluationSnapshot
{
	FADCombatSnapshot CombatSnapshot;
	TArray<FADCombatCancelRuleEvaluation> CancelRules;
	bool bHasCurrentActionData = false;
};

/** 无状态取消规则解析器；所有普通取消决策必须经由此处得出。 */
class ACTIONDEMO_API FADCombatCancelResolver final
{
public:
	static FADCombatCancelDecision Evaluate(
		const FADCombatCancelEvaluationSnapshot& Snapshot,
		const FADCombatCancelRequest& Request);

private:
	static bool DoesCancelRuleMatchRequest(const FADCombatCancelRule& Rule, const FADCombatCancelRequest& Request);
};
