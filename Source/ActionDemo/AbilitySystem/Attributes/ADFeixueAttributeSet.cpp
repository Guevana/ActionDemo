#include "AbilitySystem/Attributes/ADFeixueAttributeSet.h"

#include "GameplayEffectExtension.h"

UADFeixueAttributeSet::UADFeixueAttributeSet()
{
	InitMaxMind(300.0f);
	InitMind(0.0f);
	InitMaxChill(300.0f);
	InitChill(0.0f);
	InitMaxPreHeavyPower(3.0f);
	InitPreHeavyPower(0.0f);
	InitMaxHeavyPower(3.0f);
	InitHeavyPower(0.0f);
}

void UADFeixueAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);

	if (Attribute == GetMaxMindAttribute()
		|| Attribute == GetMaxChillAttribute()
		|| Attribute == GetMaxPreHeavyPowerAttribute()
		|| Attribute == GetMaxHeavyPowerAttribute())
	{
		NewValue = FMath::Max(0.0f, NewValue);
	}
	else if (Attribute == GetMindAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxMind());
	}
	else if (Attribute == GetChillAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxChill());
	}
	else if (Attribute == GetPreHeavyPowerAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxPreHeavyPower());
	}
	else if (Attribute == GetHeavyPowerAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxHeavyPower());
	}
}

void UADFeixueAttributeSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);

	if (Data.EvaluatedData.Attribute == GetMindAttribute())
	{
		SetMind(FMath::Clamp(GetMind(), 0.0f, GetMaxMind()));
	}
	else if (Data.EvaluatedData.Attribute == GetMaxMindAttribute())
	{
		SetMaxMind(FMath::Max(0.0f, GetMaxMind()));
		SetMind(FMath::Clamp(GetMind(), 0.0f, GetMaxMind()));
	}
	else if (Data.EvaluatedData.Attribute == GetChillAttribute())
	{
		SetChill(FMath::Clamp(GetChill(), 0.0f, GetMaxChill()));
	}
	else if (Data.EvaluatedData.Attribute == GetMaxChillAttribute())
	{
		SetMaxChill(FMath::Max(0.0f, GetMaxChill()));
		SetChill(FMath::Clamp(GetChill(), 0.0f, GetMaxChill()));
	}
	else if (Data.EvaluatedData.Attribute == GetPreHeavyPowerAttribute())
	{
		SetPreHeavyPower(FMath::Clamp(GetPreHeavyPower(), 0.0f, GetMaxPreHeavyPower()));
	}
	else if (Data.EvaluatedData.Attribute == GetMaxPreHeavyPowerAttribute())
	{
		SetMaxPreHeavyPower(FMath::Max(0.0f, GetMaxPreHeavyPower()));
		SetPreHeavyPower(FMath::Clamp(GetPreHeavyPower(), 0.0f, GetMaxPreHeavyPower()));
	}
	else if (Data.EvaluatedData.Attribute == GetHeavyPowerAttribute())
	{
		SetHeavyPower(FMath::Clamp(GetHeavyPower(), 0.0f, GetMaxHeavyPower()));
	}
	else if (Data.EvaluatedData.Attribute == GetMaxHeavyPowerAttribute())
	{
		SetMaxHeavyPower(FMath::Max(0.0f, GetMaxHeavyPower()));
		SetHeavyPower(FMath::Clamp(GetHeavyPower(), 0.0f, GetMaxHeavyPower()));
	}
}
