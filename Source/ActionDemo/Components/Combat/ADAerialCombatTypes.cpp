#include "Components/Combat/ADAerialCombatTypes.h"

bool FADAerialCombatSnapshot::IsAerialMovementActive() const
{
	return Phase == EADAerialCombatPhase::Active
		|| Phase == EADAerialCombatPhase::Handoff
		|| Phase == EADAerialCombatPhase::Descending;
}

bool FADAerialCombatSnapshot::IsDescendingOrLocked() const
{
	return Phase == EADAerialCombatPhase::Descending || Phase == EADAerialCombatPhase::LockedUntilLanding;
}

int32 FADAerialCombatStateMachine::OpenAirborneOpportunity()
{
	if (Snapshot.Phase != EADAerialCombatPhase::Grounded)
	{
		return INDEX_NONE;
	}

	++Snapshot.AirborneCycleSerial;
	Snapshot.Phase = EADAerialCombatPhase::Eligible;
	Snapshot.ActiveActionSerial = INDEX_NONE;
	Snapshot.ComboFamilyTag = FGameplayTag();
	Snapshot.bComboConsumed = false;
	return Snapshot.AirborneCycleSerial;
}

bool FADAerialCombatStateMachine::CanStartAction() const
{
	return Snapshot.Phase == EADAerialCombatPhase::Grounded
		|| (Snapshot.Phase == EADAerialCombatPhase::Eligible && !Snapshot.bComboConsumed);
}

bool FADAerialCombatStateMachine::CanContinueAction(const FGameplayTag& ComboFamilyTag) const
{
	return ComboFamilyTag.IsValid()
		&& (Snapshot.Phase == EADAerialCombatPhase::Active || Snapshot.Phase == EADAerialCombatPhase::Handoff)
		&& Snapshot.bComboConsumed
		&& Snapshot.ComboFamilyTag.MatchesTagExact(ComboFamilyTag);
}

EADAerialResolvedEntry FADAerialCombatStateMachine::ResolveEntry(
	EADAerialEntryPolicy EntryPolicy,
	const FGameplayTag& ComboFamilyTag) const
{
	if (!ComboFamilyTag.IsValid() || Snapshot.IsDescendingOrLocked())
	{
		return EADAerialResolvedEntry::Denied;
	}

	const bool bAllowsContinue = EntryPolicy == EADAerialEntryPolicy::ContinueOnly
		|| EntryPolicy == EADAerialEntryPolicy::StartOrContinue;
	if (bAllowsContinue && CanContinueAction(ComboFamilyTag))
	{
		return EADAerialResolvedEntry::Continue;
	}

	const bool bAllowsStart = EntryPolicy == EADAerialEntryPolicy::StartOnly
		|| EntryPolicy == EADAerialEntryPolicy::StartOrContinue;
	return bAllowsStart && CanStartAction() ? EADAerialResolvedEntry::Start : EADAerialResolvedEntry::Denied;
}

bool FADAerialCombatStateMachine::BeginAction(
	EADAerialResolvedEntry ResolvedEntry,
	const FGameplayTag& ComboFamilyTag,
	int32 ActionSerial)
{
	if (ActionSerial == INDEX_NONE || !ComboFamilyTag.IsValid() || ResolvedEntry == EADAerialResolvedEntry::Denied)
	{
		return false;
	}

	if (ResolvedEntry == EADAerialResolvedEntry::Start)
	{
		if (Snapshot.Phase == EADAerialCombatPhase::Grounded)
		{
			OpenAirborneOpportunity();
		}
		if (Snapshot.Phase != EADAerialCombatPhase::Eligible || Snapshot.bComboConsumed)
		{
			return false;
		}
		Snapshot.bComboConsumed = true;
		Snapshot.ComboFamilyTag = ComboFamilyTag;
	}
	else if (!CanContinueAction(ComboFamilyTag))
	{
		return false;
	}

	Snapshot.Phase = EADAerialCombatPhase::Active;
	Snapshot.ActiveActionSerial = ActionSerial;
	return true;
}

bool FADAerialCombatStateMachine::PrepareHandoff(int32 OutgoingActionSerial, const FGameplayTag& IncomingFamilyTag)
{
	if (Snapshot.Phase != EADAerialCombatPhase::Active
		|| Snapshot.ActiveActionSerial != OutgoingActionSerial
		|| !IncomingFamilyTag.IsValid()
		|| !Snapshot.ComboFamilyTag.MatchesTagExact(IncomingFamilyTag))
	{
		return false;
	}

	Snapshot.Phase = EADAerialCombatPhase::Handoff;
	return true;
}

bool FADAerialCombatStateMachine::BeginDescent(int32 AirborneCycleSerial, int32 ActionSerial)
{
	if (Snapshot.Phase != EADAerialCombatPhase::Active
		|| Snapshot.AirborneCycleSerial != AirborneCycleSerial
		|| Snapshot.ActiveActionSerial != ActionSerial)
	{
		return false;
	}

	Snapshot.Phase = EADAerialCombatPhase::Descending;
	return true;
}

bool FADAerialCombatStateMachine::EndAction(int32 ActionSerial)
{
	if (Snapshot.ActiveActionSerial != ActionSerial)
	{
		return false;
	}

	Snapshot.ActiveActionSerial = INDEX_NONE;
	if (Snapshot.Phase != EADAerialCombatPhase::Handoff)
	{
		Snapshot.Phase = EADAerialCombatPhase::LockedUntilLanding;
	}
	return true;
}

bool FADAerialCombatStateMachine::AbortHandoff(int32 OutgoingActionSerial)
{
	if (Snapshot.Phase != EADAerialCombatPhase::Handoff
		|| (Snapshot.ActiveActionSerial != INDEX_NONE && Snapshot.ActiveActionSerial != OutgoingActionSerial))
	{
		return false;
	}

	Snapshot.ActiveActionSerial = INDEX_NONE;
	Snapshot.Phase = EADAerialCombatPhase::Descending;
	return true;
}

int32 FADAerialCombatStateMachine::ResetComboUsage()
{
	++Snapshot.AirborneCycleSerial;
	Snapshot.Phase = EADAerialCombatPhase::Eligible;
	Snapshot.ActiveActionSerial = INDEX_NONE;
	Snapshot.ComboFamilyTag = FGameplayTag();
	Snapshot.bComboConsumed = false;
	return Snapshot.AirborneCycleSerial;
}

void FADAerialCombatStateMachine::Land()
{
	Snapshot.Phase = EADAerialCombatPhase::Grounded;
	Snapshot.ActiveActionSerial = INDEX_NONE;
	Snapshot.ComboFamilyTag = FGameplayTag();
	Snapshot.bComboConsumed = false;
}

void FADAerialCombatStateMachine::ResetToGrounded()
{
	++Snapshot.AirborneCycleSerial;
	Land();
}
