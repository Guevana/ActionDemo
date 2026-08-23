#include "AbilitySystem/Abilities/ADGameplayAbility.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Core/ADLog.h"
#include "GameplayEffect.h"

UADGameplayAbility::UADGameplayAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
}

bool UADGameplayAbility::CanActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags,
	const FGameplayTagContainer* TargetTags,
	FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}

	FString FailureDetail;
	const UAbilitySystemComponent* AbilitySystemComponent = ActorInfo != nullptr
		? ActorInfo->AbilitySystemComponent.Get()
		: nullptr;
	if (!ActivationConditions.Evaluate(AbilitySystemComponent, OptionalRelevantTags, &FailureDetail))
	{
		UE_LOG(LogActionDemo, Verbose,
			TEXT("[ActionDemo] Ability mechanics rejected activation. Ability=%s Reason=%s"),
			*GetNameSafe(GetClass()), *FailureDetail);
		return false;
	}
	return true;
}

void UADGameplayAbility::ActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	bSuccessfulEndRulesApplied = false;
	bSuccessfulCommitRulesApplied = false;
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
}

void UADGameplayAbility::EndAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	const bool bReplicateEndAbility,
	const bool bWasCancelled)
{
	if (!bWasCancelled && !bSuccessfulEndRulesApplied)
	{
		bSuccessfulEndRulesApplied = true;
		ApplySuccessfulEndRules(ActorInfo);
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

bool UADGameplayAbility::CommitAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	FGameplayTagContainer* OptionalRelevantTags)
{
	if (!Super::CommitAbility(Handle, ActorInfo, ActivationInfo, OptionalRelevantTags))
	{
		return false;
	}

	// 释放成功以 Commit 成功为唯一事实；同一次激活即使重复调用 Commit 也只触发一次机制规则。
	if (!bSuccessfulCommitRulesApplied)
	{
		bSuccessfulCommitRulesApplied = true;
		ApplySuccessfulCommitRules(ActorInfo);
	}
	return true;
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

void UADGameplayAbility::ApplySuccessfulEndRules(const FGameplayAbilityActorInfo* ActorInfo)
{
	ApplyMechanicRules(SuccessfulEndRules, ActorInfo);
}

void UADGameplayAbility::ApplySuccessfulCommitRules(const FGameplayAbilityActorInfo* ActorInfo)
{
	ApplyMechanicRules(SuccessfulCommitRules, ActorInfo);
}

void UADGameplayAbility::ApplyMechanicRules(
	const TArray<FADAbilitySuccessfulEndRule>& Rules,
	const FGameplayAbilityActorInfo* ActorInfo)
{
	UAbilitySystemComponent* AbilitySystemComponent = ActorInfo != nullptr
		? ActorInfo->AbilitySystemComponent.Get()
		: nullptr;
	if (AbilitySystemComponent == nullptr || Rules.IsEmpty())
	{
		return;
	}

	// 先冻结命中的规则，再执行任何 GE 变更，避免前一条规则改变后一条规则的资格。
	TArray<int32> MatchedRuleIndices;
	for (int32 RuleIndex = 0; RuleIndex < Rules.Num(); ++RuleIndex)
	{
		if (Rules[RuleIndex].Conditions.Evaluate(AbilitySystemComponent))
		{
			MatchedRuleIndices.Add(RuleIndex);
		}
	}

	for (const int32 RuleIndex : MatchedRuleIndices)
	{
		const FADAbilitySuccessfulEndRule& Rule = Rules[RuleIndex];
		for (const TSubclassOf<UGameplayEffect>& EffectClass : Rule.EffectsToRemove)
		{
			RemoveActiveEffectsOfClass(AbilitySystemComponent, EffectClass);
		}

		for (const TSubclassOf<UGameplayEffect>& EffectClass : Rule.EffectsToApply)
		{
			if (EffectClass == nullptr)
			{
				continue;
			}

			FGameplayEffectContextHandle EffectContext = AbilitySystemComponent->MakeEffectContext();
			EffectContext.AddSourceObject(ActorInfo != nullptr ? ActorInfo->AvatarActor.Get() : nullptr);
			const FGameplayEffectSpecHandle SpecHandle = AbilitySystemComponent->MakeOutgoingSpec(
				EffectClass, GetAbilityLevel(), EffectContext);
			if (SpecHandle.IsValid() && SpecHandle.Data.IsValid())
			{
				AbilitySystemComponent->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
			}
		}
	}
}

void UADGameplayAbility::RemoveActiveEffectsOfClass(
	UAbilitySystemComponent* AbilitySystemComponent,
	const TSubclassOf<UGameplayEffect> EffectClass) const
{
	if (AbilitySystemComponent == nullptr || EffectClass == nullptr)
	{
		return;
	}

	TArray<FActiveGameplayEffectHandle> HandlesToRemove;
	for (const FActiveGameplayEffectHandle& Handle : AbilitySystemComponent->GetActiveEffects(FGameplayEffectQuery()))
	{
		const FActiveGameplayEffect* ActiveEffect = AbilitySystemComponent->GetActiveGameplayEffect(Handle);
		if (ActiveEffect != nullptr && ActiveEffect->Spec.Def != nullptr && ActiveEffect->Spec.Def->IsA(EffectClass))
		{
			HandlesToRemove.Add(Handle);
		}
	}
	for (const FActiveGameplayEffectHandle& Handle : HandlesToRemove)
	{
		AbilitySystemComponent->RemoveActiveGameplayEffect(Handle);
	}
}
