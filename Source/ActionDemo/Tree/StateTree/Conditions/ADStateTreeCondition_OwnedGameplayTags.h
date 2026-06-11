#pragma once

#include "CoreMinimal.h"
#include "Blueprint/StateTreeConditionBlueprintBase.h"
#include "GameplayTagContainer.h"
#include "ADStateTreeCondition_OwnedGameplayTags.generated.h"

UENUM(BlueprintType)
enum class EADOwnedGameplayTagsConditionMode : uint8
{
	HasAny,
	HasAll,
	HasNone
};

/**
 * 判断 StateTree 拥有者角色 ASC 当前是否拥有指定 GameplayTag。
 */
UCLASS(Blueprintable, EditInlineNew)
class ACTIONDEMO_API UADStateTreeCondition_OwnedGameplayTags : public UStateTreeConditionBlueprintBase
{
	GENERATED_BODY()

protected:
	virtual bool TestCondition(FStateTreeExecutionContext& Context) const override;

	/** 多个标签的匹配方式。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|StateTree")
	EADOwnedGameplayTagsConditionMode Mode = EADOwnedGameplayTagsConditionMode::HasAny;

	/** 需要检查的 ASC Owned GameplayTags。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|StateTree")
	FGameplayTagContainer RequiredTags;

	/** true 时要求完全相同；false 时允许父子标签层级匹配。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|StateTree")
	bool bExactMatch = false;

	/** 反转最终结果，用于配置“没有某些标签”之外的特殊组合。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|StateTree")
	bool bInvertResult = false;

private:
	bool HasAnyMatchingTag(const FGameplayTagContainer& OwnedTags) const;
	bool HasMatchingTag(const FGameplayTagContainer& OwnedTags, const FGameplayTag& RequiredTag) const;
};
