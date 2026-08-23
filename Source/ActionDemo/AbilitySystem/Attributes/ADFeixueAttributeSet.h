#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Attributes/ADPlayerAttributeSet.h"
#include "ADFeixueAttributeSet.generated.h"

/** Feixue 专属角色资源。 */
UCLASS()
class ACTIONDEMO_API UADFeixueAttributeSet : public UADPlayerAttributeSet
{
	GENERATED_BODY()

public:
	UADFeixueAttributeSet();

	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Attributes|Feixue")
	FGameplayAttributeData Mind;

	AD_ATTRIBUTE_ACCESSORS(UADFeixueAttributeSet, Mind)

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Attributes|Feixue")
	FGameplayAttributeData MaxMind;

	AD_ATTRIBUTE_ACCESSORS(UADFeixueAttributeSet, MaxMind)

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Attributes|Feixue")
	FGameplayAttributeData Chill;

	AD_ATTRIBUTE_ACCESSORS(UADFeixueAttributeSet, Chill)

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Attributes|Feixue")
	FGameplayAttributeData MaxChill;

	AD_ATTRIBUTE_ACCESSORS(UADFeixueAttributeSet, MaxChill)

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Attributes|Feixue")
	FGameplayAttributeData PreHeavyPower;

	AD_ATTRIBUTE_ACCESSORS(UADFeixueAttributeSet, PreHeavyPower)

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Attributes|Feixue")
	FGameplayAttributeData MaxPreHeavyPower;

	AD_ATTRIBUTE_ACCESSORS(UADFeixueAttributeSet, MaxPreHeavyPower)

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Attributes|Feixue")
	FGameplayAttributeData HeavyPower;

	AD_ATTRIBUTE_ACCESSORS(UADFeixueAttributeSet, HeavyPower)

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Attributes|Feixue")
	FGameplayAttributeData MaxHeavyPower;

	AD_ATTRIBUTE_ACCESSORS(UADFeixueAttributeSet, MaxHeavyPower)
};
