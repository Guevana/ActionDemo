#pragma once

#include "CoreMinimal.h"
#include "Blueprint/StateTreeConditionBlueprintBase.h"
#include "GameplayTagContainer.h"
#include "ADStateTreeCondition_AerialCombat.generated.h"

UENUM(BlueprintType)
enum class EADAerialCombatConditionMode : uint8
{
	CanStartCombo,
	CanContinueCombo,
	MatchesComboFamily,
	IsDescendingOrLocked
};

/** StateTree 只读取空战快照做分支选择；最终合法性仍由 AerialCombatComponent 校验。 */
UCLASS(Blueprintable, EditInlineNew)
class ACTIONDEMO_API UADStateTreeCondition_AerialCombat : public UStateTreeConditionBlueprintBase
{
	GENERATED_BODY()

protected:
	virtual bool TestCondition(FStateTreeExecutionContext& Context) const override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|StateTree|Aerial")
	EADAerialCombatConditionMode Mode = EADAerialCombatConditionMode::CanStartCombo;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|StateTree|Aerial",
		meta = (EditCondition = "Mode == EADAerialCombatConditionMode::CanContinueCombo || Mode == EADAerialCombatConditionMode::MatchesComboFamily"))
	FGameplayTag ComboFamilyTag;
};
