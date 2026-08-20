#include "AbilitySystem/Abilities/ADGameplayAbility_AerialAttackBase.h"

#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "AbilitySystem/Data/ADCombatActionData.h"
#include "Character/Base/ADCharacterBase.h"
#include "Components/Combat/ADAerialCombatComponent.h"
#include "Core/ADLog.h"
#include "Core/Tags/ADGameplayTags.h"

namespace
{
	constexpr float RootMotionLandingBlendOutTime = 0.5f;
}

bool UADGameplayAbility_AerialAttackBase::CanActivateAttackSpecialization(
	const FGameplayAbilityActorInfo* ActorInfo) const
{
	if (!Super::CanActivateAttackSpecialization(ActorInfo)
		|| ActionData == nullptr || !ActionData->bAutoPlayMontage || ActionData->AttackMontage == nullptr
		|| !ComboFamilyTag.IsValid())
	{
		return false;
	}

	const AADCharacterBase* Character = ActorInfo != nullptr
		? Cast<AADCharacterBase>(ActorInfo->AvatarActor.Get())
		: nullptr;
	const UADAerialCombatComponent* AerialComponent = Character != nullptr
		? Character->GetAerialCombatComponent()
		: nullptr;
	return AerialComponent != nullptr
		&& AerialComponent->ResolveAerialEntry(EntryPolicy, ComboFamilyTag) != EADAerialResolvedEntry::Denied;
}

bool UADGameplayAbility_AerialAttackBase::BeginAttackSpecialization()
{
	if (!Super::BeginAttackSpecialization())
	{
		return false;
	}

	UADAerialCombatComponent* AerialComponent = GetAerialCombatComponent();
	if (AerialComponent == nullptr)
	{
		return false;
	}

	ResolvedAerialEntry = AerialComponent->ResolveAerialEntry(EntryPolicy, ComboFamilyTag);
	if (ResolvedAerialEntry == EADAerialResolvedEntry::Denied
		|| !AerialComponent->BeginAerialAction(ResolvedAerialEntry, ComboFamilyTag, RegisteredActionSerial))
	{
		return false;
	}

	RegisteredAerialCycleSerial = AerialComponent->GetSnapshot().AirborneCycleSerial;
	AerialComponent->OnAerialLanded.AddUObject(this, &UADGameplayAbility_AerialAttackBase::HandleAerialLanded);
	return !ShouldWaitForAerialDescentEvent() || StartAerialDescentEventTask();
}

void UADGameplayAbility_AerialAttackBase::CleanupAttackSpecialization(bool bWasCancelled)
{
	if (UADAerialCombatComponent* AerialComponent = GetAerialCombatComponent())
	{
		AerialComponent->OnAerialLanded.RemoveAll(this);
		const FADAerialCombatSnapshot Snapshot = AerialComponent->GetSnapshot();
		if (Snapshot.AirborneCycleSerial == RegisteredAerialCycleSerial
			&& Snapshot.ActiveActionSerial == RegisteredActionSerial)
		{
			AerialComponent->EndAerialAction(RegisteredActionSerial);
		}
	}

	AerialDescentEventTask = nullptr;
	RegisteredAerialCycleSerial = INDEX_NONE;
	ResolvedAerialEntry = EADAerialResolvedEntry::Denied;
	Super::CleanupAttackSpecialization(bWasCancelled);
}

bool UADGameplayAbility_AerialAttackBase::StartAerialDescentEventTask()
{
	AerialDescentEventTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(
		this, ADGameplayTags::Event_Aerial_Descent, nullptr, false, true);
	if (AerialDescentEventTask == nullptr)
	{
		return false;
	}

	AerialDescentEventTask->EventReceived.AddDynamic(
		this, &UADGameplayAbility_AerialAttackBase::HandleAerialDescentEvent);
	AerialDescentEventTask->ReadyForActivation();
	return true;
}

void UADGameplayAbility_AerialAttackBase::HandleAerialDescentEvent(FGameplayEventData Payload)
{
	if (!IsAerialCallbackCurrent(RegisteredAerialCycleSerial, RegisteredActionSerial)
		|| ActionData == nullptr || Payload.OptionalObject.Get() != ActionData->AttackMontage)
	{
		return;
	}

	UADAerialCombatComponent* AerialComponent = GetAerialCombatComponent();
	const FADAerialCombatSnapshot Snapshot = AerialComponent != nullptr
		? AerialComponent->GetSnapshot()
		: FADAerialCombatSnapshot();
	if (AerialComponent == nullptr || Snapshot.AirborneCycleSerial != RegisteredAerialCycleSerial
		|| Snapshot.ActiveActionSerial != RegisteredActionSerial)
	{
		return;
	}

	if (!BeginDescentFromAerialNotify(AerialComponent))
	{
		UE_LOG(LogActionDemo, Error,
			TEXT("[ActionDemo] Aerial descent notify failed current serial validation. Ability=%s CycleSerial=%d ActionSerial=%d"),
			*GetNameSafe(GetClass()), RegisteredAerialCycleSerial, RegisteredActionSerial);
		CancelAttackFromSpecialization(FString::Printf(
			TEXT("Aerial descent notify failed current serial validation. Ability=%s CycleSerial=%d ActionSerial=%d"),
			*GetNameSafe(GetClass()), RegisteredAerialCycleSerial, RegisteredActionSerial));
	}
}

bool UADGameplayAbility_AerialAttackBase::BeginDescentFromAerialNotify(
	UADAerialCombatComponent* AerialComponent)
{
	return AerialComponent != nullptr
		&& AerialComponent->BeginRootMotionDescent(RegisteredAerialCycleSerial, RegisteredActionSerial);
}

void UADGameplayAbility_AerialAttackBase::HandleAerialLanded(int32 AirborneCycleSerial, int32 ActionSerial)
{
	if (!IsAerialCallbackCurrent(AirborneCycleSerial, ActionSerial) || !IsConfiguredAttackMontageActive())
	{
		return;
	}

	bIgnoreAttackMontageAbort = true;
	StopAttackMontage(RootMotionLandingBlendOutTime);
	FinishAttackFromSpecialization();
}

bool UADGameplayAbility_AerialAttackBase::IsAerialCallbackCurrent(
	int32 AirborneCycleSerial,
	int32 ActionSerial) const
{
	return !bIsAbilityEnding && IsRegisteredActionCurrent()
		&& RegisteredAerialCycleSerial != INDEX_NONE
		&& AirborneCycleSerial == RegisteredAerialCycleSerial
		&& ActionSerial == RegisteredActionSerial;
}

UADAerialCombatComponent* UADGameplayAbility_AerialAttackBase::GetAerialCombatComponent() const
{
	const AADCharacterBase* Character = Cast<AADCharacterBase>(GetAvatarActorFromActorInfo());
	return Character != nullptr ? Character->GetAerialCombatComponent() : nullptr;
}
