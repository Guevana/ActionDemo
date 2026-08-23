#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "GameplayTagContainer.h"
#include "ADAbilityMechanicTypes.generated.h"

class UAbilitySystemComponent;
class UGameplayEffect;

UENUM(BlueprintType)
enum class EADAttributeComparison : uint8
{
	Less,
	LessOrEqual,
	Equal,
	GreaterOrEqual,
	Greater
};

UENUM(BlueprintType)
enum class EADRequiredEffectMatchMode : uint8
{
	All,
	Any
};

/** Ability 激活或成功结束规则使用的单项属性比较。 */
USTRUCT(BlueprintType)
struct ACTIONDEMO_API FADAbilityAttributeCondition
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Ability|Mechanics")
	FGameplayAttribute Attribute;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Ability|Mechanics")
	EADAttributeComparison Comparison = EADAttributeComparison::GreaterOrEqual;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Ability|Mechanics")
	float Threshold = 0.0f;

	/** Equal 比较的绝对误差；其他比较忽略。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Ability|Mechanics", meta = (ClampMin = "0.0"))
	float EqualityTolerance = KINDA_SMALL_NUMBER;

	bool IsSatisfied(float Value) const;
};

/**
 * 通用 Ability 条件。不同类别按 AND 组合；TagQuery 内部可表达任意嵌套布尔关系。
 * RequiredActiveEffects 按 RequiredEffectMatchMode 组合，BlockedActiveEffects 任一存在即拒绝。
 */
USTRUCT(BlueprintType)
struct ACTIONDEMO_API FADAbilityConditionSet
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Ability|Mechanics")
	FGameplayTagQuery OwnedTagQuery;

	/** 必须精确持有全部标签；用于互斥形态等不允许父子匹配的事实。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Ability|Mechanics")
	FGameplayTagContainer RequiredExactTags;

	/** 精确持有任一标签即拒绝。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Ability|Mechanics")
	FGameplayTagContainer BlockedExactTags;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Ability|Mechanics")
	TArray<FADAbilityAttributeCondition> AttributeConditions;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Ability|Mechanics")
	EADRequiredEffectMatchMode RequiredEffectMatchMode = EADRequiredEffectMatchMode::All;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Ability|Mechanics")
	TArray<TSubclassOf<UGameplayEffect>> RequiredActiveEffects;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Ability|Mechanics")
	TArray<TSubclassOf<UGameplayEffect>> BlockedActiveEffects;

	bool IsEmpty() const;
	bool HasValidConfiguration(FString* OutError = nullptr) const;
	bool Evaluate(
		const UAbilitySystemComponent* AbilitySystemComponent,
		FGameplayTagContainer* OptionalRelevantTags = nullptr,
		FString* OutFailureDetail = nullptr) const;

	static bool HasActiveEffectOfClass(
		const UAbilitySystemComponent* AbilitySystemComponent,
		TSubclassOf<UGameplayEffect> EffectClass);
};

/** Ability 正常结束时执行的条件化自身 GE 变更。 */
USTRUCT(BlueprintType)
struct ACTIONDEMO_API FADAbilitySuccessfulEndRule
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Ability|Mechanics")
	FADAbilityConditionSet Conditions;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Ability|Mechanics")
	TArray<TSubclassOf<UGameplayEffect>> EffectsToRemove;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Ability|Mechanics")
	TArray<TSubclassOf<UGameplayEffect>> EffectsToApply;
};
