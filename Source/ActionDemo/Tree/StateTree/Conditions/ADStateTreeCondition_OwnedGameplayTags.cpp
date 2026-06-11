#include "Tree/StateTree/Conditions/ADStateTreeCondition_OwnedGameplayTags.h"

#include "AbilitySystem/ADAbilitySystemComponent.h"
#include "Character/Base/ADCharacterBase.h"
#include "Tree/StateTree/ADStateTreeContextHelpers.h"
#include "StateTreeExecutionContext.h"

bool UADStateTreeCondition_OwnedGameplayTags::TestCondition(FStateTreeExecutionContext& Context) const
{
	const AADCharacterBase* Character = ADStateTreeContextHelpers::ResolveCharacter(GetOwnerActor(Context));
	if (Character == nullptr || Character->GetADAbilitySystemComponent() == nullptr || RequiredTags.IsEmpty())
	{
		return false;
	}

	FGameplayTagContainer OwnedTags;
	Character->GetADAbilitySystemComponent()->GetOwnedGameplayTags(OwnedTags);

	bool bResult = false;
	switch (Mode)
	{
	case EADOwnedGameplayTagsConditionMode::HasAny:
		bResult = HasAnyMatchingTag(OwnedTags);
		break;
	case EADOwnedGameplayTagsConditionMode::HasAll:
		bResult = true;
		for (const FGameplayTag& RequiredTag : RequiredTags)
		{
			if (!HasMatchingTag(OwnedTags, RequiredTag))
			{
				bResult = false;
				break;
			}
		}
		break;
	case EADOwnedGameplayTagsConditionMode::HasNone:
		bResult = !HasAnyMatchingTag(OwnedTags);
		break;
	default:
		bResult = false;
		break;
	}

	return bInvertResult ? !bResult : bResult;
}

bool UADStateTreeCondition_OwnedGameplayTags::HasAnyMatchingTag(const FGameplayTagContainer& OwnedTags) const
{
	for (const FGameplayTag& RequiredTag : RequiredTags)
	{
		if (HasMatchingTag(OwnedTags, RequiredTag))
		{
			return true;
		}
	}

	return false;
}

bool UADStateTreeCondition_OwnedGameplayTags::HasMatchingTag(const FGameplayTagContainer& OwnedTags, const FGameplayTag& RequiredTag) const
{
	if (!RequiredTag.IsValid())
	{
		return false;
	}

	for (const FGameplayTag& OwnedTag : OwnedTags)
	{
		if (bExactMatch ? OwnedTag.MatchesTagExact(RequiredTag) : OwnedTag.MatchesTag(RequiredTag))
		{
			return true;
		}
	}

	return false;
}
