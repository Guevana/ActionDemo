#include "AbilitySystem/Abilities/ADGameplayAbility_Sprint.h"

#include "AbilitySystem/Effects/ADGameplayEffect_Sprint.h"
#include "AbilitySystemComponent.h"
#include "Core/ADLog.h"
#include "Core/Tags/ADGameplayTags.h"
#include "GameplayEffect.h"

UADGameplayAbility_Sprint::UADGameplayAbility_Sprint()
{
	InputTag = ADGameplayTags::Input_Sprint;
	AbilityTag = ADGameplayTags::Ability_Sprint;
	bRequiresActionCancelRule = false;

	ActivationRequiredTags.AddTag(ADGameplayTags::State_OnGround);
	ActivationBlockedTags.AddTag(ADGameplayTags::State_Dead);
	ActivationBlockedTags.AddTag(ADGameplayTags::State_Hit_React);

	SprintEffectClass = UADGameplayEffect_Sprint::StaticClass();
}

void UADGameplayAbility_Sprint::ActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	UAbilitySystemComponent* AbilitySystemComponent = GetAbilitySystemComponentFromActorInfo();
	if (SprintEffectClass == nullptr || AbilitySystemComponent == nullptr)
	{
		UE_LOG(LogActionDemo, Error, TEXT("[ActionDemo] Sprint ability %s is missing SprintEffectClass or ASC."), *GetNameSafe(GetClass()));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	FGameplayEffectContextHandle EffectContext = AbilitySystemComponent->MakeEffectContext();
	EffectContext.AddSourceObject(GetAvatarActorFromActorInfo());

	const FGameplayEffectSpecHandle SpecHandle = AbilitySystemComponent->MakeOutgoingSpec(
		SprintEffectClass, GetAbilityLevel(), EffectContext);
	if (!SpecHandle.IsValid() || !SpecHandle.Data.IsValid())
	{
		UE_LOG(LogActionDemo, Error, TEXT("[ActionDemo] Sprint ability %s failed to build effect spec."), *GetNameSafe(GetClass()));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	SpecHandle.Data->SetSetByCallerMagnitude(ADGameplayTags::Data_SprintSpeedBonus, SprintSpeedBonus);
	ActiveSprintEffectHandle = AbilitySystemComponent->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
	if (!ActiveSprintEffectHandle.IsValid())
	{
		UE_LOG(LogActionDemo, Error, TEXT("[ActionDemo] Sprint ability %s failed to apply sprint effect."), *GetNameSafe(GetClass()));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// 疾跑是 Ability 活跃期状态：写入 State.Sprint 供 AnimBP 查询（与 HitReact 的 State.Hit.React 同模式）。
	AbilitySystemComponent->AddLooseGameplayTag(ADGameplayTags::State_Sprint);

	K2_OnAbilityActivated();
}

void UADGameplayAbility_Sprint::EndAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility,
	bool bWasCancelled)
{
	if (ActiveSprintEffectHandle.IsValid())
	{
		if (UAbilitySystemComponent* AbilitySystemComponent = GetAbilitySystemComponentFromActorInfo())
		{
			AbilitySystemComponent->RemoveActiveGameplayEffect(ActiveSprintEffectHandle);
		}
		ActiveSprintEffectHandle = FActiveGameplayEffectHandle();
	}

	if (UAbilitySystemComponent* AbilitySystemComponent = GetAbilitySystemComponentFromActorInfo())
	{
		AbilitySystemComponent->RemoveLooseGameplayTag(ADGameplayTags::State_Sprint);
	}

	K2_OnAbilityEnded(bWasCancelled);
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
