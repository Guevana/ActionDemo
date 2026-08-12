#include "AbilitySystem/Data/ADAbilitySet.h"

#include "AbilitySystem/ADAbilitySystemComponent.h"
#include "AbilitySystem/Abilities/ADGameplayAbility.h"
#include "Core/ADLog.h"
#include "GameplayEffect.h"

bool FADAbilitySetGrantedHandles::IsEmpty() const
{
	return AbilitySpecHandles.IsEmpty() && GameplayEffectHandles.IsEmpty();
}

void FADAbilitySetGrantedHandles::TakeFromAbilitySystem(UADAbilitySystemComponent* AbilitySystemComponent)
{
	if (AbilitySystemComponent == nullptr)
	{
		return;
	}

	for (const FGameplayAbilitySpecHandle& Handle : AbilitySpecHandles)
	{
		if (Handle.IsValid())
		{
			AbilitySystemComponent->ClearAbility(Handle);
		}
	}

	for (const FActiveGameplayEffectHandle& Handle : GameplayEffectHandles)
	{
		if (Handle.IsValid())
		{
			AbilitySystemComponent->RemoveActiveGameplayEffect(Handle);
		}
	}

	AbilitySpecHandles.Reset();
	GameplayEffectHandles.Reset();
}

void FADAbilitySetGrantedHandles::AddGameplayEffectHandle(FActiveGameplayEffectHandle Handle)
{
	if (Handle.IsValid())
	{
		GameplayEffectHandles.Add(Handle);
	}
}

void UADAbilitySet::GiveToAbilitySystem(
	UADAbilitySystemComponent* AbilitySystemComponent,
	FADAbilitySetGrantedHandles& OutGrantedHandles,
	UObject* SourceObject) const
{
	if (AbilitySystemComponent == nullptr || !AbilitySystemComponent->IsOwnerActorAuthoritative())
	{
		UE_LOG(LogActionDemo, Warning, TEXT("[ActionDemo] AbilitySet grant skipped: ASC is null or not authoritative. AbilitySet=%s"), *GetNameSafe(this));
		return;
	}

	for (const FADAbilitySetAbility& AbilityEntry : Abilities)
	{
		UClass* AbilityClass = AbilityEntry.AbilityClass.Get();
		if (AbilityClass == nullptr)
		{
			continue;
		}

		FGameplayAbilitySpec AbilitySpec(
			AbilityClass,
			FMath::Max(1, AbilityEntry.AbilityLevel),
			INDEX_NONE,
			SourceObject);
		const FGameplayAbilitySpecHandle GrantedHandle = AbilitySystemComponent->GiveAbility(AbilitySpec);
		if (GrantedHandle.IsValid())
		{
			OutGrantedHandles.AbilitySpecHandles.Add(GrantedHandle);
		}
	}

	for (const FADAbilitySetGameplayEffect& EffectEntry : GameplayEffects)
	{
		if (EffectEntry.GameplayEffectClass == nullptr)
		{
			continue;
		}

		FGameplayEffectContextHandle EffectContext = AbilitySystemComponent->MakeEffectContext();
		EffectContext.AddSourceObject(SourceObject);
		const FGameplayEffectSpecHandle SpecHandle = AbilitySystemComponent->MakeOutgoingSpec(
			EffectEntry.GameplayEffectClass,
			FMath::Max(0.0f, EffectEntry.EffectLevel),
			EffectContext);
		if (!SpecHandle.IsValid() || !SpecHandle.Data.IsValid())
		{
			continue;
		}

		const FActiveGameplayEffectHandle ActiveHandle = AbilitySystemComponent->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
		OutGrantedHandles.AddGameplayEffectHandle(ActiveHandle);
	}
}
