#include "AbilitySystem/Abilities/ADGameplayAbility_StyleSwitch.h"

#include "AbilitySystemComponent.h"
#include "Core/ADLog.h"
#include "Core/Tags/ADGameplayTags.h"
#include "GameplayEffect.h"
#include "GameplayTagContainer.h"

UADGameplayAbility_StyleSwitch::UADGameplayAbility_StyleSwitch()
{
	// 形态切换攻击复用通用攻击生命周期；InputTag/AbilityTag/ActionData 由蓝图子类配置。
}

bool UADGameplayAbility_StyleSwitch::CanActivateAttackSpecialization(const FGameplayAbilityActorInfo* ActorInfo) const
{
	// 未配置目标形态时拒绝激活，让切换攻击在出招前就明确失败，而不是播放完 Montage 后才发现无法切换。
	return TargetStyleEffectClass != nullptr;
}

void UADGameplayAbility_StyleSwitch::CleanupAttackSpecialization(bool bWasCancelled)
{
	Super::CleanupAttackSpecialization(bWasCancelled);

	// 只在正常完成（AD Attack Finished 消费后）切换形态；被打断/取消不切换，
	// 保证形态标签直到攻击真正结束才变化，StateTree 依据形态标签的转移不会提前触发。
	if (bWasCancelled)
	{
		return;
	}

	UAbilitySystemComponent* AbilitySystemComponent = GetAbilitySystemComponentFromActorInfo();
	if (AbilitySystemComponent == nullptr || TargetStyleEffectClass == nullptr)
	{
		UE_LOG(LogActionDemo, Error,
			TEXT("[ActionDemo] Style switch ability %s cannot apply target style at finish (missing ASC or TargetStyleEffectClass)."),
			*GetNameSafe(GetClass()));
		return;
	}

	// 先清掉所有已激活的形态 GE，保证 ASC 任何时刻只持有一种形态标签（互斥不变式）。
	FGameplayTagContainer StyleTags;
	StyleTags.AddTag(ADGameplayTags::State_Combat_CommonStyle);
	StyleTags.AddTag(ADGameplayTags::State_Combat_BurstStyle);
	AbilitySystemComponent->RemoveActiveEffectsWithGrantedTags(StyleTags);

	// 应用目标形态 GE：无限时长，角色持续持有对应 GrantedTag，直到下一次切换。
	FGameplayEffectContextHandle EffectContext = AbilitySystemComponent->MakeEffectContext();
	EffectContext.AddSourceObject(GetAvatarActorFromActorInfo());
	const FGameplayEffectSpecHandle SpecHandle = AbilitySystemComponent->MakeOutgoingSpec(
		TargetStyleEffectClass, GetAbilityLevel(), EffectContext);
	if (!SpecHandle.IsValid() || !SpecHandle.Data.IsValid())
	{
		UE_LOG(LogActionDemo, Error,
			TEXT("[ActionDemo] Style switch ability %s failed to build target style effect spec."),
			*GetNameSafe(GetClass()));
		return;
	}

	AbilitySystemComponent->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());

	UE_LOG(LogActionDemo, Verbose,
		TEXT("[ActionDemo] Combat style switched. Ability=%s TargetStyleEffect=%s"),
		*GetNameSafe(GetClass()), *GetNameSafe(TargetStyleEffectClass.Get()));
}
