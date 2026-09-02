#include "Components/Input/ADAbilityQueueComponent.h"

#include "HAL/PlatformTime.h"

UADAbilityQueueComponent::UADAbilityQueueComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

FADBufferedInputSnapshot UADAbilityQueueComponent::BufferInputTag(
	const FGameplayTag& InputTag,
	const bool bHighPriorityCancelInput,
	const double CurrentTimeSeconds)
{
	if (!InputTag.IsValid())
	{
		return FADBufferedInputSnapshot();
	}

	++NextRevision;
	if (NextRevision == 0)
	{
		++NextRevision;
	}

	BufferedInput.InputTag = InputTag;
	BufferedInput.bHighPriority = bHighPriorityCancelInput;
	BufferedInput.Revision = NextRevision;
	BufferedInput.BufferedAtSeconds = ResolveMonotonicTime(CurrentTimeSeconds);
	return BufferedInput;
}

bool UADAbilityQueueComponent::PeekFreshBufferedInput(
	FADBufferedInputSnapshot& OutSnapshot,
	const double CurrentTimeSeconds) const
{
	OutSnapshot = FADBufferedInputSnapshot();
	if (!IsSnapshotFresh(BufferedInput, ResolveMonotonicTime(CurrentTimeSeconds)))
	{
		return false;
	}

	OutSnapshot = BufferedInput;
	return true;
}

bool UADAbilityQueueComponent::ConsumeBufferedInputIfRevisionMatches(
	const FADBufferedInputSnapshot& ExpectedSnapshot)
{
	if (!ExpectedSnapshot.IsValid()
		|| BufferedInput.Revision != ExpectedSnapshot.Revision
		|| !BufferedInput.InputTag.MatchesTagExact(ExpectedSnapshot.InputTag))
	{
		return false;
	}

	ClearBufferedInput();
	return true;
}

void UADAbilityQueueComponent::ClearBufferedInput()
{
	BufferedInput = FADBufferedInputSnapshot();
}

bool UADAbilityQueueComponent::HasBufferedInput() const
{
	FADBufferedInputSnapshot Snapshot;
	return PeekFreshBufferedInput(Snapshot);
}

double UADAbilityQueueComponent::ResolveMonotonicTime(const double CurrentTimeSeconds)
{
	return CurrentTimeSeconds >= 0.0 ? CurrentTimeSeconds : FPlatformTime::Seconds();
}

bool UADAbilityQueueComponent::IsSnapshotFresh(
	const FADBufferedInputSnapshot& Snapshot,
	const double CurrentTimeSeconds) const
{
	if (!Snapshot.IsValid())
	{
		return false;
	}
	if (BufferedInputLifetime <= 0.0)
	{
		return true;
	}

	return CurrentTimeSeconds >= Snapshot.BufferedAtSeconds
		&& CurrentTimeSeconds - Snapshot.BufferedAtSeconds <= BufferedInputLifetime;
}
