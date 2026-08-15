#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "AbilitySystemComponent.h"
#include "ADBaseAttributeSet.generated.h"

#define AD_ATTRIBUTE_ACCESSORS(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_GETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_SETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_INITTER(PropertyName)

/**
 * 玩家和敌人共有的基础属性集。
 */
UCLASS()
class ACTIONDEMO_API UADBaseAttributeSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	UADBaseAttributeSet();

	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Attributes")
	FGameplayAttributeData Health;

	AD_ATTRIBUTE_ACCESSORS(UADBaseAttributeSet, Health)

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Attributes")
	FGameplayAttributeData MaxHealth;

	AD_ATTRIBUTE_ACCESSORS(UADBaseAttributeSet, MaxHealth)

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Attributes")
	FGameplayAttributeData AttackPower;

	AD_ATTRIBUTE_ACCESSORS(UADBaseAttributeSet, AttackPower)

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Attributes")
	FGameplayAttributeData Defense;

	AD_ATTRIBUTE_ACCESSORS(UADBaseAttributeSet, Defense)

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Attributes")
	FGameplayAttributeData Toughness;

	AD_ATTRIBUTE_ACCESSORS(UADBaseAttributeSet, Toughness)

	/** 基础移动速度，作为 CharacterMovement.MaxWalkSpeed 的唯一事实源；疾跑等临时加速由 GE 修改本属性。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Attributes")
	FGameplayAttributeData MoveSpeed;

	AD_ATTRIBUTE_ACCESSORS(UADBaseAttributeSet, MoveSpeed)

};
