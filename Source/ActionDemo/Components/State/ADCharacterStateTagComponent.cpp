#include "Components/State/ADCharacterStateTagComponent.h"

#include "AbilitySystem/ADAbilitySystemComponent.h"
#include "Character/Base/ADCharacterBase.h"
#include "Components/Combat/ADAerialCombatComponent.h"
#include "Core/Tags/ADGameplayTags.h"

UADCharacterStateTagComponent::UADCharacterStateTagComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UADCharacterStateTagComponent::BeginPlay()
{
	Super::BeginPlay();
	CacheOwnerReferences();
}

void UADCharacterStateTagComponent::InitializeStateTags()
{
	CacheOwnerReferences();
	SyncMovementStateTags();
}

void UADCharacterStateTagComponent::SyncMovementStateTags()
{
	if (OwnerCharacter == nullptr || OwnerAbilitySystemComponent == nullptr || OwnerMovementComponent == nullptr)
	{
		CacheOwnerReferences();
	}

	if (OwnerAbilitySystemComponent == nullptr || OwnerMovementComponent == nullptr || HasStateTag(ADGameplayTags::State_Dead, true))
	{
		ClearMovementStateTags();
		return;
	}

	switch (OwnerMovementComponent->MovementMode)
	{
	case MOVE_Falling:
		SetLooseTagEnabled(ADGameplayTags::State_InAir, true);
		SetLooseTagEnabled(ADGameplayTags::State_OnGround, false);
		break;
	case MOVE_Flying:
		// MOVE_Flying 也可能由飞行载具等其他系统使用；只有空战组件持有控制权时才映射为战斗空中事实。
		if (OwnerCharacter != nullptr && OwnerCharacter->GetAerialCombatComponent() != nullptr &&
			OwnerCharacter->GetAerialCombatComponent()->IsAerialCombatActive())
		{
			SetLooseTagEnabled(ADGameplayTags::State_InAir, true);
			SetLooseTagEnabled(ADGameplayTags::State_OnGround, false);
		}
		else
		{
			ClearMovementStateTags();
		}
		break;
	case MOVE_Walking:
	case MOVE_NavWalking:
		SetLooseTagEnabled(ADGameplayTags::State_OnGround, true);
		SetLooseTagEnabled(ADGameplayTags::State_InAir, false);
		break;
	default:
		ClearMovementStateTags();
		break;
	}
}

void UADCharacterStateTagComponent::HandleMovementModeChanged(EMovementMode PrevMovementMode, uint8 PreviousCustomMode)
{
	CacheOwnerReferences();
	SyncMovementStateTags();
}

void UADCharacterStateTagComponent::MarkDead()
{
	if (OwnerAbilitySystemComponent == nullptr)
	{
		CacheOwnerReferences();
	}

	SetLooseTagEnabled(ADGameplayTags::State_Dead, true);
	ClearMovementStateTags();
}

void UADCharacterStateTagComponent::ClearMovementStateTags()
{
	if (OwnerAbilitySystemComponent == nullptr)
	{
		CacheOwnerReferences();
	}

	SetLooseTagEnabled(ADGameplayTags::State_InAir, false);
	SetLooseTagEnabled(ADGameplayTags::State_OnGround, false);
}

bool UADCharacterStateTagComponent::HasStateTag(FGameplayTag Tag, bool bExactMatch) const
{
	if (OwnerAbilitySystemComponent == nullptr || !Tag.IsValid())
	{
		return false;
	}

	if (!bExactMatch)
	{
		return OwnerAbilitySystemComponent->HasMatchingGameplayTag(Tag);
	}

	return HasExactOwnedTag(Tag);
}

void UADCharacterStateTagComponent::CacheOwnerReferences()
{
	OwnerCharacter = Cast<AADCharacterBase>(GetOwner());
	OwnerAbilitySystemComponent = OwnerCharacter != nullptr ? OwnerCharacter->GetADAbilitySystemComponent() : nullptr;
	OwnerMovementComponent = OwnerCharacter != nullptr ? OwnerCharacter->GetCharacterMovement() : nullptr;
}

void UADCharacterStateTagComponent::SetLooseTagEnabled(const FGameplayTag& Tag, bool bEnabled) const
{
	if (OwnerAbilitySystemComponent == nullptr || !Tag.IsValid())
	{
		return;
	}

	const bool bHasTag = HasExactOwnedTag(Tag);
	if (bEnabled && !bHasTag)
	{
		OwnerAbilitySystemComponent->AddLooseGameplayTag(Tag);
	}
	else if (!bEnabled && bHasTag)
	{
		OwnerAbilitySystemComponent->RemoveLooseGameplayTag(Tag);
	}
}

bool UADCharacterStateTagComponent::HasExactOwnedTag(const FGameplayTag& Tag) const
{
	if (OwnerAbilitySystemComponent == nullptr || !Tag.IsValid())
	{
		return false;
	}

	FGameplayTagContainer OwnedTags;
	OwnerAbilitySystemComponent->GetOwnedGameplayTags(OwnedTags);
	return OwnedTags.HasTagExact(Tag);
}
