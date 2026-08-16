#include "AbilitySystem/Effects/ADGameplayEffect_CombatStyle.h"

#include "Core/Tags/ADGameplayTags.h"
#include "GameplayEffectComponents/TargetTagsGameplayEffectComponent.h"

namespace
{
/**
 * 经 TargetTags 组件授予形态标签。
 * AddComponent 内部使用 NewObject(NAME_None)，不能在构造函数里调用（会触发
 * "empty name can't be used to create default subobjects" 致命错误），
 * 因此放到 PostInitProperties 阶段执行；FindOrAddComponent 同时避免重复添加。
 */
void GrantCombatStyleTag(UGameplayEffect* Effect, const FGameplayTag& StyleTag)
{
	UTargetTagsGameplayEffectComponent& TargetTagsComponent = Effect->FindOrAddComponent<UTargetTagsGameplayEffectComponent>();
	FInheritedTagContainer GrantedTags;
	GrantedTags.AddTag(StyleTag);
	TargetTagsComponent.SetAndApplyTargetTagChanges(GrantedTags);
}
}

UADGameplayEffect_CommonStyle::UADGameplayEffect_CommonStyle()
{
	DurationPolicy = EGameplayEffectDurationType::Infinite;
}

void UADGameplayEffect_CommonStyle::PostInitProperties()
{
	Super::PostInitProperties();
	GrantCombatStyleTag(this, ADGameplayTags::State_Combat_CommonStyle);
}

UADGameplayEffect_BurstStyle::UADGameplayEffect_BurstStyle()
{
	DurationPolicy = EGameplayEffectDurationType::Infinite;
}

void UADGameplayEffect_BurstStyle::PostInitProperties()
{
	Super::PostInitProperties();
	GrantCombatStyleTag(this, ADGameplayTags::State_Combat_BurstStyle);
}
