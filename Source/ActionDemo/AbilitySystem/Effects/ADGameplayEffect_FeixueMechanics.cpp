#include "AbilitySystem/Effects/ADGameplayEffect_FeixueMechanics.h"

#include "AbilitySystem/Attributes/ADFeixueAttributeSet.h"
#include "Core/Tags/ADGameplayTags.h"
#include "GameplayEffectComponents/TargetTagsGameplayEffectComponent.h"

namespace
{
void GrantMechanicStatusTag(UGameplayEffect* Effect, const FGameplayTag& StatusTag)
{
	UTargetTagsGameplayEffectComponent& TargetTagsComponent = Effect->FindOrAddComponent<UTargetTagsGameplayEffectComponent>();
	FInheritedTagContainer GrantedTags;
	GrantedTags.AddTag(StatusTag);
	TargetTagsComponent.SetAndApplyTargetTagChanges(GrantedTags);
}

FGameplayModifierInfo MakeAttributeModifier(const FGameplayAttribute& Attribute, const float Magnitude)
{
	FGameplayModifierInfo Modifier;
	Modifier.Attribute = Attribute;
	Modifier.ModifierOp = EGameplayModOp::Additive;
	Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(Magnitude));
	return Modifier;
}
}

UADGameplayEffect_FeixueMindGain100::UADGameplayEffect_FeixueMindGain100()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;
	Modifiers.Add(MakeAttributeModifier(UADFeixueAttributeSet::GetMindAttribute(), 100.0f));
}

UADGameplayEffect_FeixueMindCost300::UADGameplayEffect_FeixueMindCost300()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;
	Modifiers.Add(MakeAttributeModifier(UADFeixueAttributeSet::GetMindAttribute(), -300.0f));
}

#define AD_DEFINE_FEIXUE_RESOURCE_EFFECT(ClassName, AttributeName, Magnitude) \
	ClassName::ClassName() \
	{ \
		DurationPolicy = EGameplayEffectDurationType::Instant; \
		Modifiers.Add(MakeAttributeModifier(UADFeixueAttributeSet::Get##AttributeName##Attribute(), Magnitude)); \
	}

AD_DEFINE_FEIXUE_RESOURCE_EFFECT(UADGameplayEffect_FeixueChillGain10, Chill, 10.0f)
AD_DEFINE_FEIXUE_RESOURCE_EFFECT(UADGameplayEffect_FeixueChillGain50, Chill, 50.0f)
AD_DEFINE_FEIXUE_RESOURCE_EFFECT(UADGameplayEffect_FeixueChillGain100, Chill, 100.0f)
AD_DEFINE_FEIXUE_RESOURCE_EFFECT(UADGameplayEffect_FeixueChillCost100, Chill, -100.0f)
AD_DEFINE_FEIXUE_RESOURCE_EFFECT(UADGameplayEffect_FeixuePreHeavyPowerGain3, PreHeavyPower, 3.0f)
AD_DEFINE_FEIXUE_RESOURCE_EFFECT(UADGameplayEffect_FeixuePreHeavyPowerCost1, PreHeavyPower, -1.0f)
AD_DEFINE_FEIXUE_RESOURCE_EFFECT(UADGameplayEffect_FeixueHeavyPowerGain1, HeavyPower, 1.0f)
AD_DEFINE_FEIXUE_RESOURCE_EFFECT(UADGameplayEffect_FeixueHeavyPowerCost3, HeavyPower, -3.0f)

#undef AD_DEFINE_FEIXUE_RESOURCE_EFFECT

UADGameplayEffect_FeixueCommonAttack3BonusWindow::UADGameplayEffect_FeixueCommonAttack3BonusWindow()
{
	DurationPolicy = EGameplayEffectDurationType::Infinite;
	PRAGMA_DISABLE_DEPRECATION_WARNINGS
	StackingType = EGameplayEffectStackingType::AggregateByTarget;
	PRAGMA_ENABLE_DEPRECATION_WARNINGS
	StackLimitCount = 1;
}

void UADGameplayEffect_FeixueCommonAttack3BonusWindow::PostInitProperties()
{
	Super::PostInitProperties();
	GrantMechanicStatusTag(this, ADGameplayTags::Status_Mechanic_Feixue_CommonAttack3BonusReady);
}

UADGameplayEffect_FeixueLiberationReady::UADGameplayEffect_FeixueLiberationReady()
{
	DurationPolicy = EGameplayEffectDurationType::Infinite;
	PRAGMA_DISABLE_DEPRECATION_WARNINGS
	StackingType = EGameplayEffectStackingType::AggregateByTarget;
	PRAGMA_ENABLE_DEPRECATION_WARNINGS
	StackLimitCount = 1;
}

void UADGameplayEffect_FeixueLiberationReady::PostInitProperties()
{
	Super::PostInitProperties();
	GrantMechanicStatusTag(this, ADGameplayTags::Status_Mechanic_Feixue_LiberationReady);
}
