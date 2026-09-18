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

	// 消费是「输入被采纳」的唯一权威信号：先留副本再清空，避免广播时快照已失效。
	const FADBufferedInputSnapshot ConsumedSnapshot = BufferedInput;
	ClearBufferedInput();
	OnBufferedInputConsumed.Broadcast(ConsumedSnapshot);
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

void UADAbilityQueueComponent::PressInput(FGameplayTag Tag)
{
 if (!Tag.IsValid()) return;
 auto& State = HeldInputs.FindOrAdd(Tag);
 if (!State.bHeld) { State.Serial = ++NextPressSerial; State.bHeld = true; State.bDispatched = false; }
}
bool UADAbilityQueueComponent::TryDispatchHeldInput(FGameplayTag Tag)
{
	auto* State = HeldInputs.Find(Tag);
	if (!State || !State->bHeld || State->bDispatched) return false;
	State->bDispatched = true;
	return true;
}
void UADAbilityQueueComponent::ReleaseInput(FGameplayTag Tag, bool bCancelled)
{
 auto* State = HeldInputs.Find(Tag);
 if (!State || !State->bHeld) return;
 State->bHeld = false;
 const uint64 Serial = State->Serial;
 OnHeldInputReleased.Broadcast(Tag, Serial, bCancelled);
}
void UADAbilityQueueComponent::ClearHeldInputs()
{
 TArray<FGameplayTag> Tags; HeldInputs.GetKeys(Tags);
 for (auto Tag : Tags) ReleaseInput(Tag, true);
}
