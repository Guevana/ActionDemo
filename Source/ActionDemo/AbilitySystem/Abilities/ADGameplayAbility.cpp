#include "AbilitySystem/Abilities/ADGameplayAbility.h"

#include "AbilitySystemGlobals.h"

UADGameplayAbility::UADGameplayAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
}

bool UADGameplayAbility::CanCommitAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	FGameplayTagContainer* OptionalRelevantTags) const
{
	// 与引擎 CommitCheck 保持同源：先做句柄/来源合法性校验，再查冷却与消耗（尊重全局忽略开关）。
	// 只读、无副作用，供 ASC 在取消当前动作前确认目标 Ability 真能提交。
	if (!Handle.IsValid() || ActorInfo == nullptr || ActorInfo->AbilitySystemComponent == nullptr)
	{
		return false;
	}

	const UAbilitySystemGlobals& AbilitySystemGlobals = UAbilitySystemGlobals::Get();
	if (!AbilitySystemGlobals.ShouldIgnoreCooldowns() && !CheckCooldown(Handle, ActorInfo, OptionalRelevantTags))
	{
		return false;
	}
	if (!AbilitySystemGlobals.ShouldIgnoreCosts() && !CheckCost(Handle, ActorInfo, OptionalRelevantTags))
	{
		return false;
	}
	return true;
}
