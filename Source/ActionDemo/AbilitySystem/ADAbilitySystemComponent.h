#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/ADAbilityAvailabilityTypes.h"
#include "AbilitySystemComponent.h"
#include "Components/Combat/ADCombatAbilityExecutionTypes.h"
#include "ADAbilitySystemComponent.generated.h"

/**
 * 项目 AbilitySystemComponent 基类。
 * 用于承接通用的 Ability 激活、输入和标签工具逻辑。
 */
UCLASS()
class ACTIONDEMO_API UADAbilitySystemComponent : public UAbilitySystemComponent
{
	GENERATED_BODY()

public:
	/**
	 * 只读查询精确 ActionTag 对应 Ability 的基础机制资格。
	 * 只检查 CanActivateAbility 与 CanCommitAbility，不评估取消规则、StateTree、空战入口或输入缓冲。
	 */
	UFUNCTION(BlueprintPure, Category = "ActionDemo|Ability|Query")
	FADAbilityAvailabilityResult QueryAbilityAvailabilityByActionTag(FGameplayTag ActionTag) const;

	/** 尝试激活带有指定输入标签的 Ability。 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Ability")
	bool TryActivateAbilityByInputTag(const FGameplayTag& InputTag, bool bHighPriorityCancelInput = false);

	/** 按动作标签尝试激活对应的已授予 Ability；动作标签由 UADGameplayAbility::AbilityTag 提供。 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Ability")
	bool TryActivateGrantedAbilityByActionTag(
		const FGameplayTag& ActionTag,
		const FGameplayTag& SourceInputTag = FGameplayTag(),
		bool bHighPriorityCancelInput = false);

	/** C++ 诊断入口：保留从 GAS 预检、取消规则到攻击实例启动失败的完整原因。 */
	FADCombatAbilityExecutionResult TryActivateGrantedAbilityByActionTagDetailed(
		const FGameplayTag& ActionTag,
		const FGameplayTag& SourceInputTag = FGameplayTag(),
		bool bHighPriorityCancelInput = false);

	/** 返回指定动作实例最近一次运行时诊断；用于 StateTree Trace 观察异步 Montage/Notify 故障。 */
	FString GetAttackRuntimeDiagnosticByActionTag(const FGameplayTag& ActionTag) const;

	/** 取消当前仍在执行的攻击 Ability，用于连段派生前回收上一段动作所有权。 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Ability")
	bool CancelActiveAttackAbilities();

	/** 取消所有 InputTag 精确匹配且当前活跃的 Ability；用于按住式动作（如疾跑）的松开取消。 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Ability")
	bool CancelAbilityByInputTag(const FGameplayTag& InputTag);

protected:
	/** 在已授予 Ability 中激活第一个满足谓词的实例；bCancelWhenActiveAndRepeatable 控制重复输入取消语义。 */
	bool TryActivateFirstMatchingSpec(
		TFunctionRef<bool(const class UADGameplayAbility&)> Predicate,
		const FGameplayTag& SourceInputTag,
		bool bHighPriorityCancelInput,
		bool bCancelWhenActiveAndRepeatable,
		FADCombatAbilityExecutionResult* OutResult = nullptr);

	bool TryActivateAbilitySpecWithCancelCheck(
		FGameplayAbilitySpec& AbilitySpec,
		const FGameplayTag& SourceInputTag,
		bool bHighPriorityCancelInput,
		FADCombatAbilityExecutionResult* OutResult = nullptr);
};
