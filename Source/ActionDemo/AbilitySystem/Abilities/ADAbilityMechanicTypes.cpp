#include "AbilitySystem/Abilities/ADAbilityMechanicTypes.h"

#include "AbilitySystemComponent.h"
#include "Core/Tags/ADGameplayTags.h"
#include "GameplayEffect.h"

namespace
{
void SetFailure(FString* OutFailureDetail, FString&& Detail)
{
	if (OutFailureDetail != nullptr)
	{
		*OutFailureDetail = MoveTemp(Detail);
	}
}

bool IsEffectClassConfigured(const TSubclassOf<UGameplayEffect>& EffectClass)
{
	return EffectClass.Get() != nullptr;
}
}

bool FADAbilityAttributeCondition::IsSatisfied(const float Value) const
{
	switch (Comparison)
	{
	case EADAttributeComparison::Less:
		return Value < Threshold;
	case EADAttributeComparison::LessOrEqual:
		return Value <= Threshold;
	case EADAttributeComparison::Equal:
		return FMath::IsNearlyEqual(Value, Threshold, FMath::Max(0.0f, EqualityTolerance));
	case EADAttributeComparison::GreaterOrEqual:
		return Value >= Threshold;
	case EADAttributeComparison::Greater:
		return Value > Threshold;
	default:
		return false;
	}
}

bool FADAbilityConditionSet::IsEmpty() const
{
	return OwnedTagQuery.IsEmpty()
		&& RequiredExactTags.IsEmpty()
		&& BlockedExactTags.IsEmpty()
		&& AttributeConditions.IsEmpty()
		&& RequiredActiveEffects.IsEmpty()
		&& BlockedActiveEffects.IsEmpty();
}

bool FADAbilityConditionSet::HasValidConfiguration(FString* OutError) const
{
	for (int32 Index = 0; Index < AttributeConditions.Num(); ++Index)
	{
		if (!AttributeConditions[Index].Attribute.IsValid())
		{
			SetFailure(OutError, FString::Printf(TEXT("AttributeConditions[%d] has no Attribute."), Index));
			return false;
		}
	}

	for (int32 Index = 0; Index < RequiredActiveEffects.Num(); ++Index)
	{
		if (!IsEffectClassConfigured(RequiredActiveEffects[Index]))
		{
			SetFailure(OutError, FString::Printf(TEXT("RequiredActiveEffects[%d] is null."), Index));
			return false;
		}
	}
	for (int32 Index = 0; Index < BlockedActiveEffects.Num(); ++Index)
	{
		if (!IsEffectClassConfigured(BlockedActiveEffects[Index]))
		{
			SetFailure(OutError, FString::Printf(TEXT("BlockedActiveEffects[%d] is null."), Index));
			return false;
		}
	}
	return true;
}

bool FADAbilityConditionSet::Evaluate(
	const UAbilitySystemComponent* AbilitySystemComponent,
	FGameplayTagContainer* OptionalRelevantTags,
	FString* OutFailureDetail) const
{
	if (IsEmpty())
	{
		return true;
	}

	FString ConfigurationError;
	if (AbilitySystemComponent == nullptr || !HasValidConfiguration(&ConfigurationError))
	{
		SetFailure(OutFailureDetail, AbilitySystemComponent == nullptr
			? FString(TEXT("AbilitySystemComponent is null."))
			: MoveTemp(ConfigurationError));
		return false;
	}

	FGameplayTagContainer OwnedTags;
	AbilitySystemComponent->GetOwnedGameplayTags(OwnedTags);
	if ((!OwnedTagQuery.IsEmpty() && !OwnedTagQuery.Matches(OwnedTags))
		|| !OwnedTags.HasAllExact(RequiredExactTags)
		|| OwnedTags.HasAnyExact(BlockedExactTags))
	{
		if (OptionalRelevantTags != nullptr)
		{
			OptionalRelevantTags->AddTag(ADGameplayTags::Ability_ActivateFail_Requirement_Tag);
		}
		SetFailure(OutFailureDetail, FString(TEXT("Owned GameplayTag requirements are not satisfied.")));
		return false;
	}

	for (const FADAbilityAttributeCondition& Condition : AttributeConditions)
	{
		if (!AbilitySystemComponent->HasAttributeSetForAttribute(Condition.Attribute))
		{
			if (OptionalRelevantTags != nullptr)
			{
				OptionalRelevantTags->AddTag(ADGameplayTags::Ability_ActivateFail_Requirement_Attribute);
			}
			SetFailure(OutFailureDetail, FString::Printf(
				TEXT("ASC does not own Attribute %s."), *Condition.Attribute.GetName()));
			return false;
		}

		const float Value = AbilitySystemComponent->GetNumericAttribute(Condition.Attribute);
		if (!Condition.IsSatisfied(Value))
		{
			if (OptionalRelevantTags != nullptr)
			{
				OptionalRelevantTags->AddTag(ADGameplayTags::Ability_ActivateFail_Requirement_Attribute);
			}
			SetFailure(OutFailureDetail, FString::Printf(
				TEXT("Attribute %s value %.3f does not satisfy comparison %d against %.3f."),
				*Condition.Attribute.GetName(), Value, static_cast<int32>(Condition.Comparison), Condition.Threshold));
			return false;
		}
	}

	int32 RequiredEffectsMatched = 0;
	for (const TSubclassOf<UGameplayEffect>& EffectClass : RequiredActiveEffects)
	{
		RequiredEffectsMatched += HasActiveEffectOfClass(AbilitySystemComponent, EffectClass) ? 1 : 0;
	}
	const bool bRequiredEffectsSatisfied = RequiredActiveEffects.IsEmpty()
		|| (RequiredEffectMatchMode == EADRequiredEffectMatchMode::All
			? RequiredEffectsMatched == RequiredActiveEffects.Num()
			: RequiredEffectsMatched > 0);
	const bool bHasBlockedEffect = BlockedActiveEffects.ContainsByPredicate(
		[AbilitySystemComponent](const TSubclassOf<UGameplayEffect>& EffectClass)
		{
			return HasActiveEffectOfClass(AbilitySystemComponent, EffectClass);
		});
	if (!bRequiredEffectsSatisfied || bHasBlockedEffect)
	{
		if (OptionalRelevantTags != nullptr)
		{
			OptionalRelevantTags->AddTag(ADGameplayTags::Ability_ActivateFail_Requirement_Effect);
		}
		SetFailure(OutFailureDetail, !bRequiredEffectsSatisfied
			? FString(TEXT("Required active GameplayEffect requirements are not satisfied."))
			: FString(TEXT("A blocked active GameplayEffect is present.")));
		return false;
	}

	return true;
}

bool FADAbilityConditionSet::HasActiveEffectOfClass(
	const UAbilitySystemComponent* AbilitySystemComponent,
	const TSubclassOf<UGameplayEffect> EffectClass)
{
	if (AbilitySystemComponent == nullptr || EffectClass == nullptr)
	{
		return false;
	}

	for (const FActiveGameplayEffectHandle& Handle : AbilitySystemComponent->GetActiveEffects(FGameplayEffectQuery()))
	{
		const FActiveGameplayEffect* ActiveEffect = AbilitySystemComponent->GetActiveGameplayEffect(Handle);
		if (ActiveEffect != nullptr && ActiveEffect->Spec.Def != nullptr && ActiveEffect->Spec.Def->IsA(EffectClass))
		{
			return true;
		}
	}
	return false;
}
