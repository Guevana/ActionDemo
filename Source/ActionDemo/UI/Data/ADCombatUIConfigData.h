#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "ADCombatUIConfigData.generated.h"

/** 一项由 UI 观察的数值资源；机制事实仍由 AttributeSet 持有。 */
USTRUCT(BlueprintType)
struct ACTIONDEMO_API FADUIAttributeBinding
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|UI")
	FName ViewId;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|UI")
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|UI")
	FGameplayAttribute CurrentAttribute;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|UI")
	FGameplayAttribute MaxAttribute;
};

/** 一项由 UI 观察的 Ability；只保存稳定 ActionTag，不复制激活条件。 */
USTRUCT(BlueprintType)
struct ACTIONDEMO_API FADUIAbilityBinding
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|UI")
	FName ViewId;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|UI")
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|UI")
	FGameplayTag ActionTag;
};

/** PlayerController 使用的只读战斗 UI 观察清单。 */
UCLASS(BlueprintType)
class ACTIONDEMO_API UADCombatUIConfigData : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|UI")
	TArray<FADUIAttributeBinding> Attributes;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|UI")
	TArray<FADUIAbilityBinding> Abilities;
};
