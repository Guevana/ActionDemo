#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Attributes/ADBaseAttributeSet.h"
#include "ADPlayerAttributeSet.generated.h"

/**
 * 玩家专用属性集。
 * 当前只继承基础属性，后续玩家独有属性放在这里。
 */
UCLASS()
class ACTIONDEMO_API UADPlayerAttributeSet : public UADBaseAttributeSet
{
	GENERATED_BODY()

public:
	UADPlayerAttributeSet();

	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Attributes|Player")
	FGameplayAttributeData Stamina;

	AD_ATTRIBUTE_ACCESSORS(UADPlayerAttributeSet, Stamina)

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Attributes|Player")
	FGameplayAttributeData MaxStamina;

	AD_ATTRIBUTE_ACCESSORS(UADPlayerAttributeSet, MaxStamina)

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Attributes|Player")
	FGameplayAttributeData Energy;

	AD_ATTRIBUTE_ACCESSORS(UADPlayerAttributeSet, Energy)

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Attributes|Player")
	FGameplayAttributeData MaxEnergy;

	AD_ATTRIBUTE_ACCESSORS(UADPlayerAttributeSet, MaxEnergy)
};
