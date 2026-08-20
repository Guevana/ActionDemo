#include "AbilitySystem/Abilities/ADGameplayAbility_LandingAttack.h"

#include "AbilitySystem/Data/ADCombatActionData.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/Notifies/ADAnimNotify_AerialDescent.h"
#include "Components/Combat/ADAerialCombatComponent.h"
#include "Core/ADLog.h"

FName UADGameplayAbility_LandingAttack::ResolveAttackMontageStartSection() const
{
	return StartSectionName;
}

bool UADGameplayAbility_LandingAttack::HandleAttackMontageStarted()
{
	if (!Super::HandleAttackMontageStarted())
	{
		return false;
	}
	if (!HasValidLandingMontageTopology())
	{
		UE_LOG(LogActionDemo, Error,
			TEXT("[ActionDemo] Landing attack has invalid configured section topology. Ability=%s Montage=%s Start=%s Loop=%s End=%s"),
			*GetNameSafe(GetClass()), *GetNameSafe(ActionData != nullptr ? ActionData->AttackMontage : nullptr),
			*StartSectionName.ToString(), *LoopSectionName.ToString(), *EndSectionName.ToString());
		return false;
	}
	if (!IsConfiguredAttackMontageActive() || !ReassertLandingStartSection())
	{
		UE_LOG(LogActionDemo, Error,
			TEXT("[ActionDemo] Landing attack failed to enter its configured Start section. Ability=%s Montage=%s Start=%s"),
			*GetNameSafe(GetClass()), *GetNameSafe(ActionData != nullptr ? ActionData->AttackMontage : nullptr),
			*StartSectionName.ToString());
		return false;
	}

	UADAerialCombatComponent* AerialComponent = GetAerialCombatComponent();
	return AerialComponent != nullptr
		&& AerialComponent->BeginLandingAttackWindup(RegisteredAerialCycleSerial, RegisteredActionSerial);
}

bool UADGameplayAbility_LandingAttack::BeginDescentFromAerialNotify(
	UADAerialCombatComponent* AerialComponent)
{
	return AerialComponent != nullptr
		&& AerialComponent->BeginGravityDescent(RegisteredAerialCycleSerial, RegisteredActionSerial);
}

bool UADGameplayAbility_LandingAttack::CanConsumeAttackFinishedEvent(const FGameplayEventData& Payload) const
{
	if (!Super::CanConsumeAttackFinishedEvent(Payload) || !bLandingSectionStarted
		|| ActionData == nullptr || ActionData->AttackMontage == nullptr)
	{
		return false;
	}

	const UAnimInstance* AnimInstance = GetAttackAnimInstance();
	return AnimInstance != nullptr
		&& AnimInstance->Montage_GetCurrentSection(ActionData->AttackMontage) == EndSectionName;
}

void UADGameplayAbility_LandingAttack::CleanupAttackSpecialization(bool bWasCancelled)
{
	bLandingSectionStarted = false;
	Super::CleanupAttackSpecialization(bWasCancelled);
}

void UADGameplayAbility_LandingAttack::HandleAerialLanded(int32 AirborneCycleSerial, int32 ActionSerial)
{
	if (!IsAerialCallbackCurrent(AirborneCycleSerial, ActionSerial) || !IsConfiguredAttackMontageActive())
	{
		return;
	}

	if (TryEnterEndSection())
	{
		return;
	}

	UE_LOG(LogActionDemo, Error,
		TEXT("[ActionDemo] Landing attack could not enter configured End section. Ability=%s Montage=%s End=%s CycleSerial=%d ActionSerial=%d"),
		*GetNameSafe(GetClass()), *GetNameSafe(ActionData != nullptr ? ActionData->AttackMontage : nullptr),
		*EndSectionName.ToString(), AirborneCycleSerial, ActionSerial);
	CancelAttackFromSpecialization(FString::Printf(
		TEXT("Landing attack could not enter configured End section. Ability=%s Montage=%s End=%s CycleSerial=%d ActionSerial=%d"),
		*GetNameSafe(GetClass()), *GetNameSafe(ActionData != nullptr ? ActionData->AttackMontage : nullptr),
		*EndSectionName.ToString(), AirborneCycleSerial, ActionSerial));
}

bool UADGameplayAbility_LandingAttack::HasValidLandingMontageTopology() const
{
	if (ActionData == nullptr || ActionData->AttackMontage == nullptr)
	{
		return false;
	}

	const UAnimMontage* Montage = ActionData->AttackMontage;
	if (StartSectionName.IsNone() || LoopSectionName.IsNone() || EndSectionName.IsNone()
		|| StartSectionName == LoopSectionName || StartSectionName == EndSectionName || LoopSectionName == EndSectionName)
	{
		return false;
	}

	const int32 StartIndex = Montage->GetSectionIndex(StartSectionName);
	const int32 LoopIndex = Montage->GetSectionIndex(LoopSectionName);
	const int32 EndIndex = Montage->GetSectionIndex(EndSectionName);
	if (StartIndex == INDEX_NONE || LoopIndex == INDEX_NONE || EndIndex == INDEX_NONE
		|| Montage->CompositeSections[StartIndex].GetTime() >= Montage->CompositeSections[LoopIndex].GetTime()
		|| Montage->CompositeSections[LoopIndex].GetTime() >= Montage->CompositeSections[EndIndex].GetTime()
		|| Montage->CompositeSections[StartIndex].NextSectionName != LoopSectionName
		|| Montage->CompositeSections[LoopIndex].NextSectionName != LoopSectionName
		|| !Montage->CompositeSections[EndIndex].NextSectionName.IsNone())
	{
		return false;
	}

	int32 DescentNotifyCount = 0;
	for (const FAnimNotifyEvent& NotifyEvent : Montage->Notifies)
	{
		if (Cast<UADAnimNotify_AerialDescent>(NotifyEvent.Notify) != nullptr)
		{
			++DescentNotifyCount;
			if (Montage->GetSectionIndexFromPosition(NotifyEvent.GetTriggerTime()) != StartIndex)
			{
				return false;
			}
		}
	}
	return DescentNotifyCount == 1;
}

bool UADGameplayAbility_LandingAttack::ReassertLandingStartSection()
{
	if (ActionData == nullptr || ActionData->AttackMontage == nullptr)
	{
		return false;
	}

	UAnimInstance* AnimInstance = GetAttackAnimInstance();
	const int32 StartIndex = ActionData->AttackMontage->GetSectionIndex(StartSectionName);
	if (AnimInstance == nullptr || StartIndex == INDEX_NONE)
	{
		return false;
	}

	// PlayMontageAndWait 已接收 StartSection；此处再次钉住精确起点，避免同组 Montage 交接时沿用默认位置。
	AnimInstance->Montage_JumpToSection(StartSectionName, ActionData->AttackMontage);
	AnimInstance->Montage_SetPosition(
		ActionData->AttackMontage,
		ActionData->AttackMontage->CompositeSections[StartIndex].GetTime());
	return AnimInstance->Montage_GetCurrentSection(ActionData->AttackMontage) == StartSectionName;
}

bool UADGameplayAbility_LandingAttack::TryEnterEndSection()
{
	if (bLandingSectionStarted || !HasValidLandingMontageTopology() || !IsConfiguredAttackMontageActive())
	{
		return false;
	}

	UAnimInstance* AnimInstance = GetAttackAnimInstance();
	if (AnimInstance == nullptr)
	{
		return false;
	}

	bLandingSectionStarted = true;
	AnimInstance->Montage_JumpToSection(EndSectionName, ActionData->AttackMontage);
	return true;
}
