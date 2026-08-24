#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "AbilitySystem/Abilities/ADAbilityMechanicTypes.h"
#include "ADGameplayAbility.generated.h"

/**
 * 项目通用 Ability 基类。
 * C++ 负责统一的 Ability 生命周期骨架，蓝图子类负责参数配置与细节表现扩展。
 */
UCLASS(Blueprintable, Abstract)
class ACTIONDEMO_API UADGameplayAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UADGameplayAbility();

	/** Ability 对应的输入标签，用于从输入缓冲或 StateTree 请求激活。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Ability")
	FGameplayTag InputTag;

	/** Ability 的核心分类标签。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Ability")
	FGameplayTag AbilityTag;

	/** 已激活时再次收到同一输入标签，是否取消当前 Ability。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Ability")
	bool bCancelAbilityOnRepeatedInput = false;

	/** 当前已有动作占用时，激活本 Ability 是否需要通过动作取消规则。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Ability|Cancel")
	bool bRequiresActionCancelRule = false;

	/** 激活资格的通用 Tag / Attribute / Active GE 条件。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Ability|Mechanics")
	FADAbilityConditionSet ActivationConditions;

	/** 仅在 Ability 正常结束时执行；取消、Commit 失败和异常路径不会触发。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Ability|Mechanics")
	TArray<FADAbilitySuccessfulEndRule> SuccessfulEndRules;

	/** CommitAbility 成功后立即执行；动作后续被取消也不会回滚。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Ability|Mechanics")
	TArray<FADAbilitySuccessfulEndRule> SuccessfulCommitRules;

	virtual bool CanActivateAbility(
		FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags = nullptr,
		const FGameplayTagContainer* TargetTags = nullptr,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

	virtual void ActivateAbility(
		FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		FGameplayAbilityActivationInfo ActivationInfo,
		const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(
		FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		FGameplayAbilityActivationInfo ActivationInfo,
		bool bReplicateEndAbility,
		bool bWasCancelled) override;

	virtual bool CommitAbility(
		FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		FGameplayAbilityActivationInfo ActivationInfo,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) override;

	/**
	 * Commit 前只读预检：与引擎 CommitCheck 同源（冷却 + 消耗，尊重全局忽略开关），无副作用。
	 * ASC 在取消当前动作前调用，避免"先取消旧动作、随后 Commit 失败"导致旧动作被白白取消且无法恢复。
	 */
	virtual bool CanCommitAbility(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const;

protected:
	void ApplySuccessfulEndRules(const FGameplayAbilityActorInfo* ActorInfo);
	void ApplySuccessfulCommitRules(const FGameplayAbilityActorInfo* ActorInfo);
	void ApplyMechanicRules(
		const TArray<FADAbilitySuccessfulEndRule>& Rules,
		const FGameplayAbilityActorInfo* ActorInfo);
	void RemoveActiveEffectsOfClass(
		UAbilitySystemComponent* AbilitySystemComponent,
		TSubclassOf<UGameplayEffect> EffectClass) const;

	/** Ability 提交成功后的蓝图扩展点。 */
	UFUNCTION(BlueprintImplementableEvent, Category = "ActionDemo|Ability", meta = (DisplayName = "On Ability Activated"))
	void K2_OnAbilityActivated();

	/** Ability 结束前的蓝图扩展点。 */
	UFUNCTION(BlueprintImplementableEvent, Category = "ActionDemo|Ability", meta = (DisplayName = "On Ability Ended"))
	void K2_OnAbilityEnded(bool bWasCancelled);

	bool bSuccessfulEndRulesApplied = false;
	bool bSuccessfulCommitRulesApplied = false;

#if WITH_DEV_AUTOMATION_TESTS
	friend class FADAbilityMechanicConditionsTest;
	friend class FADAbilityAvailabilityQueryTest;
#endif
};
