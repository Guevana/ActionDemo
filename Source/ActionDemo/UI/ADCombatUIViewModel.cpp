#include "UI/ADCombatUIViewModel.h"

#include "AbilitySystem/ADAbilitySystemComponent.h"
#include "Character/Player/ADPlayerCharacter.h"
#include "Engine/World.h"
#include "GameplayAbilitySpec.h"
#include "GameplayEffect.h"
#include "TimerManager.h"

namespace
{
constexpr float AbilityRefreshIntervalSeconds = 0.1f;
}

void UADCombatUIViewModel::BindToCharacter(
	AADPlayerCharacter* Character,
	UADCombatUIConfigData* Config)
{
	Unbind();
	if (!IsValid(Character) || Config == nullptr)
	{
		OnFullSnapshotReady.Broadcast();
		return;
	}

	UADAbilitySystemComponent* AbilitySystem = Character->GetADAbilitySystemComponent();
	if (AbilitySystem == nullptr)
	{
		OnFullSnapshotReady.Broadcast();
		return;
	}

	BoundCharacter = Character;
	BoundAbilitySystem = AbilitySystem;
	BoundConfig = Config;
	BuildInitialSnapshots();
	BindRuntimeDelegates();
	StartRefreshTimer();
	OnFullSnapshotReady.Broadcast();
}

void UADCombatUIViewModel::Unbind()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(AbilityRefreshTimerHandle);
	}

	if (UADAbilitySystemComponent* AbilitySystem = BoundAbilitySystem.Get())
	{
		for (const FAttributeDelegateBinding& Binding : AttributeDelegateBindings)
		{
			AbilitySystem->GetGameplayAttributeValueChangeDelegate(Binding.Attribute).Remove(Binding.Handle);
		}
		AbilitySystem->AbilityCommittedCallbacks.Remove(AbilityCommittedHandle);
		AbilitySystem->OnAbilityEnded.Remove(AbilityEndedHandle);
		AbilitySystem->OnActiveGameplayEffectAddedDelegateToSelf.Remove(ActiveEffectAddedHandle);
		AbilitySystem->OnAnyGameplayEffectRemovedDelegate().Remove(ActiveEffectRemovedHandle);
	}

	AttributeDelegateBindings.Reset();
	AbilityCommittedHandle.Reset();
	AbilityEndedHandle.Reset();
	ActiveEffectAddedHandle.Reset();
	ActiveEffectRemovedHandle.Reset();
	AbilityRefreshTimerHandle.Invalidate();
	BoundCharacter.Reset();
	BoundAbilitySystem.Reset();
	BoundConfig = nullptr;
	AttributeStates.Reset();
	AbilityStates.Reset();
}

UWorld* UADCombatUIViewModel::GetWorld() const
{
	if (const AADPlayerCharacter* Character = BoundCharacter.Get())
	{
		return Character->GetWorld();
	}
	return GetOuter() != nullptr ? GetOuter()->GetWorld() : nullptr;
}

void UADCombatUIViewModel::BuildInitialSnapshots()
{
	AttributeStates.SetNum(BoundConfig->Attributes.Num());
	for (int32 Index = 0; Index < AttributeStates.Num(); ++Index)
	{
		RefreshAttributeState(Index, false);
	}

	AbilityStates.SetNum(BoundConfig->Abilities.Num());
	RefreshAbilityStates();
}

void UADCombatUIViewModel::BindRuntimeDelegates()
{
	UADAbilitySystemComponent* AbilitySystem = BoundAbilitySystem.Get();
	if (AbilitySystem == nullptr || BoundConfig == nullptr)
	{
		return;
	}

	TSet<FGameplayAttribute> UniqueAttributes;
	for (const FADUIAttributeBinding& Binding : BoundConfig->Attributes)
	{
		if (Binding.CurrentAttribute.IsValid())
		{
			UniqueAttributes.Add(Binding.CurrentAttribute);
		}
		if (Binding.MaxAttribute.IsValid())
		{
			UniqueAttributes.Add(Binding.MaxAttribute);
		}
	}

	for (const FGameplayAttribute& Attribute : UniqueAttributes)
	{
		FAttributeDelegateBinding& Binding = AttributeDelegateBindings.AddDefaulted_GetRef();
		Binding.Attribute = Attribute;
		Binding.Handle = AbilitySystem->GetGameplayAttributeValueChangeDelegate(Attribute)
			.AddUObject(this, &UADCombatUIViewModel::HandleAttributeChanged);
	}

	AbilityCommittedHandle = AbilitySystem->AbilityCommittedCallbacks.AddUObject(
		this, &UADCombatUIViewModel::HandleAbilityCommitted);
	AbilityEndedHandle = AbilitySystem->OnAbilityEnded.AddUObject(
		this, &UADCombatUIViewModel::HandleAbilityEnded);
	ActiveEffectAddedHandle = AbilitySystem->OnActiveGameplayEffectAddedDelegateToSelf.AddUObject(
		this, &UADCombatUIViewModel::HandleActiveEffectAdded);
	ActiveEffectRemovedHandle = AbilitySystem->OnAnyGameplayEffectRemovedDelegate().AddUObject(
		this, &UADCombatUIViewModel::HandleActiveEffectRemoved);
}

void UADCombatUIViewModel::StartRefreshTimer()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			AbilityRefreshTimerHandle,
			this,
			&UADCombatUIViewModel::RefreshAbilityStates,
			AbilityRefreshIntervalSeconds,
			true);
	}
}

void UADCombatUIViewModel::RefreshAttributeState(const int32 Index, const bool bBroadcastChanges)
{
	if (BoundConfig == nullptr || !BoundConfig->Attributes.IsValidIndex(Index) || !AttributeStates.IsValidIndex(Index))
	{
		return;
	}

	const FADUIAttributeBinding& Binding = BoundConfig->Attributes[Index];
	FADUIAttributeState NewState;
	NewState.ViewId = Binding.ViewId;
	NewState.DisplayName = Binding.DisplayName;

	if (const UADAbilitySystemComponent* AbilitySystem = BoundAbilitySystem.Get())
	{
		NewState.bIsValid = Binding.CurrentAttribute.IsValid()
			&& Binding.MaxAttribute.IsValid()
			&& AbilitySystem->HasAttributeSetForAttribute(Binding.CurrentAttribute)
			&& AbilitySystem->HasAttributeSetForAttribute(Binding.MaxAttribute);
		if (NewState.bIsValid)
		{
			NewState.CurrentValue = AbilitySystem->GetNumericAttribute(Binding.CurrentAttribute);
			NewState.MaxValue = AbilitySystem->GetNumericAttribute(Binding.MaxAttribute);
			NewState.NormalizedValue = NewState.MaxValue > 0.0f
				? FMath::Clamp(NewState.CurrentValue / NewState.MaxValue, 0.0f, 1.0f)
				: 0.0f;
		}
	}

	const bool bChanged = !AreAttributeStatesEqual(AttributeStates[Index], NewState);
	AttributeStates[Index] = NewState;
	if (bBroadcastChanges && bChanged)
	{
		OnAttributeStateChanged.Broadcast(NewState.ViewId, NewState);
	}
}

void UADCombatUIViewModel::RefreshAbilityStates()
{
	if (BoundConfig == nullptr)
	{
		return;
	}

	if (AbilityStates.Num() != BoundConfig->Abilities.Num())
	{
		AbilityStates.SetNum(BoundConfig->Abilities.Num());
	}

	const UADAbilitySystemComponent* AbilitySystem = BoundAbilitySystem.Get();
	for (int32 Index = 0; Index < BoundConfig->Abilities.Num(); ++Index)
	{
		const FADUIAbilityBinding& Binding = BoundConfig->Abilities[Index];
		FADUIAbilityState NewState;
		NewState.ViewId = Binding.ViewId;
		NewState.DisplayName = Binding.DisplayName;
		NewState.ActionTag = Binding.ActionTag;
		if (AbilitySystem != nullptr)
		{
			const FADAbilityAvailabilityResult Availability =
				AbilitySystem->QueryAbilityAvailabilityByActionTag(Binding.ActionTag);
			NewState.bIsGranted = Availability.bIsGranted;
			NewState.bIsActive = Availability.bIsActive;
			NewState.bMechanicallyAvailable = Availability.bMechanicallyAvailable;
		}

		const bool bChanged = !AreAbilityStatesEqual(AbilityStates[Index], NewState);
		AbilityStates[Index] = NewState;
		if (bChanged)
		{
			OnAbilityStateChanged.Broadcast(NewState.ViewId, NewState);
		}
	}
}

void UADCombatUIViewModel::HandleAttributeChanged(const FOnAttributeChangeData& ChangeData)
{
	if (BoundConfig == nullptr)
	{
		return;
	}

	for (int32 Index = 0; Index < BoundConfig->Attributes.Num(); ++Index)
	{
		const FADUIAttributeBinding& Binding = BoundConfig->Attributes[Index];
		if (Binding.CurrentAttribute == ChangeData.Attribute || Binding.MaxAttribute == ChangeData.Attribute)
		{
			RefreshAttributeState(Index, true);
		}
	}
	RefreshAbilityStates();
}

void UADCombatUIViewModel::HandleAbilityCommitted(UGameplayAbility* Ability)
{
	RefreshAbilityStates();
}

void UADCombatUIViewModel::HandleAbilityEnded(const FAbilityEndedData& EndedData)
{
	RefreshAbilityStates();
}

void UADCombatUIViewModel::HandleActiveEffectAdded(
	UAbilitySystemComponent* TargetASC,
	const FGameplayEffectSpec& EffectSpec,
	FActiveGameplayEffectHandle EffectHandle)
{
	RefreshAbilityStates();
}

void UADCombatUIViewModel::HandleActiveEffectRemoved(const FActiveGameplayEffect& ActiveEffect)
{
	RefreshAbilityStates();
}

bool UADCombatUIViewModel::AreAttributeStatesEqual(
	const FADUIAttributeState& Left,
	const FADUIAttributeState& Right)
{
	return Left.ViewId == Right.ViewId
		&& Left.DisplayName.EqualTo(Right.DisplayName)
		&& Left.bIsValid == Right.bIsValid
		&& FMath::IsNearlyEqual(Left.CurrentValue, Right.CurrentValue)
		&& FMath::IsNearlyEqual(Left.MaxValue, Right.MaxValue)
		&& FMath::IsNearlyEqual(Left.NormalizedValue, Right.NormalizedValue);
}

bool UADCombatUIViewModel::AreAbilityStatesEqual(
	const FADUIAbilityState& Left,
	const FADUIAbilityState& Right)
{
	return Left.ViewId == Right.ViewId
		&& Left.DisplayName.EqualTo(Right.DisplayName)
		&& Left.ActionTag == Right.ActionTag
		&& Left.bIsGranted == Right.bIsGranted
		&& Left.bIsActive == Right.bIsActive
		&& Left.bMechanicallyAvailable == Right.bMechanicallyAvailable;
}
