#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "ADAbilityAvailabilityTypes.generated.h"

/** 只读 Ability 机制资格查询的失败阶段；不包含取消规则、StateTree 或空战入口。 */
UENUM(BlueprintType)
enum class EADAbilityAvailabilityFailureStage : uint8
{
	None,
	InvalidRequest,
	NotGranted,
	ActivationRejected,
	CommitRejected
};

/** UI 与调试工具使用的无副作用 Ability 机制资格快照。 */
USTRUCT(BlueprintType)
struct ACTIONDEMO_API FADAbilityAvailabilityResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Ability|Query")
	FGameplayTag ActionTag;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Ability|Query")
	bool bIsGranted = false;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Ability|Query")
	bool bIsActive = false;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Ability|Query")
	bool bPassesActivation = false;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Ability|Query")
	bool bPassesCommit = false;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Ability|Query")
	bool bMechanicallyAvailable = false;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Ability|Query")
	EADAbilityAvailabilityFailureStage FailureStage = EADAbilityAvailabilityFailureStage::InvalidRequest;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Ability|Query")
	FGameplayTagContainer RelevantTags;
};
