#include "Components/Input/ADAbilityQueueComponent.h"

UADAbilityQueueComponent::UADAbilityQueueComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UADAbilityQueueComponent::BufferInputTagWithDispatch(const FGameplayTag& InputTag, bool bDirectAbility, bool bHighPriorityCancelInput)
{
	BufferedInputTag = InputTag;
	BufferedInputTime = GetWorld() != nullptr ? GetWorld()->GetTimeSeconds() : -1.0f;
	bBufferedInputDirectAbility = bDirectAbility;
	bBufferedInputHighPriority = bHighPriorityCancelInput;
}

void UADAbilityQueueComponent::ClearBufferedInput()
{
	BufferedInputTag = FGameplayTag();
	BufferedInputTime = -1.0f;
	bBufferedInputDirectAbility = false;
	bBufferedInputHighPriority = false;
}

FGameplayTag UADAbilityQueueComponent::GetBufferedInputTag() const
{
	return IsBufferedInputFresh() ? BufferedInputTag : FGameplayTag();
}

bool UADAbilityQueueComponent::IsBufferedInputForDirectAbility() const
{
	return HasBufferedInput() && bBufferedInputDirectAbility;
}

bool UADAbilityQueueComponent::IsBufferedInputHighPriority() const
{
	return HasBufferedInput() && bBufferedInputHighPriority;
}

bool UADAbilityQueueComponent::HasBufferedInput() const
{
	return BufferedInputTag.IsValid() && IsBufferedInputFresh();
}

bool UADAbilityQueueComponent::IsBufferedInputFresh() const
{
	if (!BufferedInputTag.IsValid())
	{
		return false;
	}

	if (BufferedInputLifetime <= 0.0f)
	{
		return true;
	}

	const UWorld* World = GetWorld();
	if (World == nullptr || BufferedInputTime < 0.0f)
	{
		return false;
	}

	return World->GetTimeSeconds() - BufferedInputTime <= BufferedInputLifetime;
}

bool UADAbilityQueueComponent::ConsumeBufferedInput(FGameplayTag& OutInputTag)
{
	if (!HasBufferedInput())
	{
		ClearBufferedInput();
		return false;
	}

	OutInputTag = BufferedInputTag;
	ClearBufferedInput();
	return true;
}

bool UADAbilityQueueComponent::ConsumeBufferedInputIfMatches(
	const FGameplayTag& ExpectedInputTag,
	FGameplayTag& OutInputTag,
	bool& bOutHighPriorityCancelInput)
{
	bOutHighPriorityCancelInput = false;
	if (!ExpectedInputTag.IsValid() || !HasBufferedInput() || !BufferedInputTag.MatchesTagExact(ExpectedInputTag))
	{
		return false;
	}

	bOutHighPriorityCancelInput = bBufferedInputHighPriority;
	return ConsumeBufferedInput(OutInputTag);
}
