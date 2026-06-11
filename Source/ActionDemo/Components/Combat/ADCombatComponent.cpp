#include "Components/Combat/ADCombatComponent.h"

#include "AbilitySystem/ADAbilitySystemComponent.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_AttackBase.h"
#include "AbilitySystem/Data/ADCombatActionData.h"
#include "Animation/AnimInstance.h"
#include "Character/Base/ADCharacterBase.h"
#include "Components/Combat/ADCombatHitReceiverInterface.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/Tags/ADGameplayTags.h"
#include "GameFramework/Actor.h"
#include "AbilitySystemBlueprintLibrary.h"

UADCombatComponent::UADCombatComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

int32 UADCombatComponent::NotifyActionStartedWithContext(const FGameplayTag& ActionTag, TSubclassOf<UGameplayAbility> AbilityClass)
{
	CurrentActionTag = ActionTag;
	CurrentActionSerial = ++NextActionSerial;
	CurrentActionAbilityClass = AbilityClass;
	CurrentActionStartTime = GetWorld() != nullptr ? GetWorld()->GetTimeSeconds() : -1.0f;
	LastCompletedActionTag = FGameplayTag();
	LastCompletedActionSerial = INDEX_NONE;
	LastCompletedActionAbilityClass = nullptr;
	ResetCancelWindowState();

	return CurrentActionSerial;
}

void UADCombatComponent::NotifyActionEndedByContext(const FGameplayTag& ActionTag, int32 ActionSerial)
{
	if (!ActionTag.IsValid())
	{
		return;
	}

	if (!IsCurrentActionContext(ActionTag, ActionSerial))
	{
		UE_LOG(
			LogTemp,
			Verbose,
			TEXT("[ActionDemo] Ignore stale action end. EndedAction=%s EndedSerial=%d CurrentAction=%s CurrentSerial=%d"),
			*ActionTag.ToString(),
			ActionSerial,
			*CurrentActionTag.ToString(),
			CurrentActionSerial);
		return;
	}

	LastCompletedActionTag = CurrentActionTag;
	LastCompletedActionSerial = CurrentActionSerial;
	LastCompletedActionAbilityClass = CurrentActionAbilityClass;
	CurrentActionTag = FGameplayTag();
	CurrentActionSerial = INDEX_NONE;
	CurrentActionAbilityClass = nullptr;
	CurrentActionStartTime = -1.0f;
	ResetCancelWindowState();
	UE_LOG(
			LogTemp,
			Verbose,
			TEXT("[ActionDemo] LastCompletedActionTag=%s"),*LastCompletedActionTag.ToString());
}

bool UADCombatComponent::IsCurrentActionContext(const FGameplayTag& ActionTag, int32 ActionSerial) const
{
	if (!CurrentActionTag.MatchesTagExact(ActionTag))
	{
		return false;
	}

	return ActionSerial == INDEX_NONE || CurrentActionSerial == ActionSerial;
}

void UADCombatComponent::SetCancelWindowEnabled(bool bEnabled)
{
	const bool bWasInCancelWindow = bInCancelWindow;
	bInCancelWindow = bEnabled;
	if (!bEnabled)
	{
		CancelWindowNotifyCount = 0;
	}

	SyncCancelWindowTag();
	BroadcastCancelWindowOpenedIfNeeded(bWasInCancelWindow);
}

void UADCombatComponent::BeginCancelWindowFromNotify()
{
	const bool bWasInCancelWindow = bInCancelWindow;
	++CancelWindowNotifyCount;
	bInCancelWindow = true;
	SyncCancelWindowTag();
	BroadcastCancelWindowOpenedIfNeeded(bWasInCancelWindow);
}

void UADCombatComponent::EndCancelWindowFromNotify()
{
	CancelWindowNotifyCount = FMath::Max(0, CancelWindowNotifyCount - 1);
	bInCancelWindow = CancelWindowNotifyCount > 0;
	SyncCancelWindowTag();
}

void UADCombatComponent::ResetCancelWindowState()
{
	CancelWindowNotifyCount = 0;
	bInCancelWindow = false;
	SyncCancelWindowTag();
}

void UADCombatComponent::ResetCombatState()
{
	CurrentActionTag = FGameplayTag();
	CurrentActionSerial = INDEX_NONE;
	CurrentActionAbilityClass = nullptr;
	CurrentActionStartTime = -1.0f;
	LastCompletedActionTag = FGameplayTag();
	LastCompletedActionSerial = INDEX_NONE;
	LastCompletedActionAbilityClass = nullptr;
	ResetCancelWindowState();
}

bool UADCombatComponent::HasActiveAction() const
{
	return CurrentActionTag.IsValid();
}

bool UADCombatComponent::StopResidualActionMontage()
{
	if (HasActiveAction() || LastCompletedActionAbilityClass == nullptr)
	{
		return false;
	}

	const UADGameplayAbility_AttackBase* AttackCDO = Cast<UADGameplayAbility_AttackBase>(LastCompletedActionAbilityClass->GetDefaultObject());
	if (AttackCDO == nullptr || AttackCDO->ActionData == nullptr || AttackCDO->ActionData->AttackMontage == nullptr)
	{
		return false;
	}

	const AADCharacterBase* Character = Cast<AADCharacterBase>(GetOwner());
	if (Character == nullptr || Character->GetMesh() == nullptr)
	{
		return false;
	}

	UAnimInstance* AnimInstance = Character->GetMesh()->GetAnimInstance();
	if (AnimInstance == nullptr || !AnimInstance->Montage_IsActive(AttackCDO->ActionData->AttackMontage))
	{
		return false;
	}

	AnimInstance->Montage_Stop(
		AttackCDO->ActionData->CancelMontageBlendOutTime,
		AttackCDO->ActionData->AttackMontage);
	return true;
}

void UADCombatComponent::HandleHitConfirmed(const FADCombatHitEventData& HitData)
{
	FADCombatHitEventData ResolvedHitData = HitData;
	FillHitDataFromCurrentAction(ResolvedHitData);

	if (ResolvedHitData.InstigatorCharacter == nullptr || ResolvedHitData.TargetCharacter == nullptr)
	{
		return;
	}

	if (ResolvedHitData.InstigatorCharacter->IsDead() || ResolvedHitData.TargetCharacter->IsDead())
	{
		return;
	}

	if (TryHandlePerfectDodge(ResolvedHitData))
	{
		return;
	}

	UE_LOG(
		LogTemp,
		Log,
		TEXT("[ActionDemo] Combat hit confirmed. Source=%s Target=%s Action=%s Event=%s LockedTarget=%d"),
		ResolvedHitData.InstigatorCharacter != nullptr ? *ResolvedHitData.InstigatorCharacter->GetName() : TEXT("None"),
		ResolvedHitData.TargetCharacter != nullptr ? *ResolvedHitData.TargetCharacter->GetName() : TEXT("None"),
		*ResolvedHitData.SourceActionTag.ToString(),
		*ResolvedHitData.HitEventTag.ToString(),
		ResolvedHitData.bHitLockedTarget);

	OnCombatHitConfirmed.Broadcast(ResolvedHitData);
	SendHitGameplayEvent(ResolvedHitData);
}

void UADCombatComponent::FillHitDataFromCurrentAction(FADCombatHitEventData& HitData) const
{
	HitData.DamageScale = 1.0f;

	if (CurrentActionAbilityClass == nullptr)
	{
		return;
	}

	const UADGameplayAbility_AttackBase* AttackCDO = Cast<UADGameplayAbility_AttackBase>(CurrentActionAbilityClass->GetDefaultObject());
	if (AttackCDO == nullptr)
	{
		return;
	}

	if (AttackCDO->ActionData != nullptr)
	{
		HitData.DamageEffectClass = AttackCDO->ActionData->DamageEffectClass;
		HitData.DamageScale = FMath::Max(0.0f, AttackCDO->ActionData->DamageScale);
	}
}

void UADCombatComponent::SyncCancelWindowTag()
{
	const AActor* OwnerActor = GetOwner();
	const AADCharacterBase* Character = Cast<AADCharacterBase>(OwnerActor);
	if (Character == nullptr || Character->GetADAbilitySystemComponent() == nullptr)
	{
		return;
	}

	if (bInCancelWindow)
	{
		Character->GetADAbilitySystemComponent()->AddLooseGameplayTag(ADGameplayTags::Ability_Cancel_Active);
	}
	else
	{
		Character->GetADAbilitySystemComponent()->RemoveLooseGameplayTag(ADGameplayTags::Ability_Cancel_Active);
	}
}

void UADCombatComponent::BroadcastCancelWindowOpenedIfNeeded(bool bWasInCancelWindow)
{
	if (!bWasInCancelWindow && bInCancelWindow)
	{
		OnCancelWindowOpened.Broadcast();
	}
}

void UADCombatComponent::SendHitGameplayEvent(const FADCombatHitEventData& HitData) const
{
	if (HitData.TargetCharacter == nullptr || !HitData.HitEventTag.IsValid())
	{
		return;
	}

	FGameplayEventData EventData;
	EventData.EventTag = HitData.HitEventTag;
	EventData.Instigator = HitData.InstigatorCharacter;
	EventData.Target = HitData.TargetCharacter;
	EventData.EventMagnitude = HitData.DamageScale;
	EventData.OptionalObject = HitData.DamageEffectClass.Get();
	if (HitData.SourceActionTag.IsValid())
	{
		EventData.InstigatorTags.AddTag(HitData.SourceActionTag);
	}

	if (HitData.InstigatorCharacter != nullptr && HitData.InstigatorCharacter->GetADAbilitySystemComponent() != nullptr)
	{
		EventData.ContextHandle = HitData.InstigatorCharacter->GetADAbilitySystemComponent()->MakeEffectContext();
		EventData.ContextHandle.AddInstigator(HitData.InstigatorCharacter, HitData.InstigatorCharacter);
		EventData.ContextHandle.AddHitResult(HitData.HitResult, true);
	}

	UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(HitData.TargetCharacter, HitData.HitEventTag, EventData);

	if (HitData.TargetCharacter->GetClass()->ImplementsInterface(UADCombatHitReceiverInterface::StaticClass()))
	{
		IADCombatHitReceiverInterface::Execute_ReceiveCombatHit(HitData.TargetCharacter, HitData);
	}
}

bool UADCombatComponent::TryHandlePerfectDodge(const FADCombatHitEventData& HitData) const
{
	if (HitData.TargetCharacter == nullptr || HitData.TargetCharacter->GetADAbilitySystemComponent() == nullptr)
	{
		return false;
	}

	if (!HitData.TargetCharacter->GetADAbilitySystemComponent()->HasMatchingGameplayTag(ADGameplayTags::State_Dodge_Perfect))
	{
		return false;
	}

	UE_LOG(
		LogTemp,
		Log,
		TEXT("[ActionDemo] Perfect dodge triggered. Source=%s Target=%s Action=%s"),
		HitData.InstigatorCharacter != nullptr ? *HitData.InstigatorCharacter->GetName() : TEXT("None"),
		*HitData.TargetCharacter->GetName(),
		*HitData.SourceActionTag.ToString());

	SendPerfectDodgeGameplayEvent(HitData);
	return true;
}

void UADCombatComponent::SendPerfectDodgeGameplayEvent(const FADCombatHitEventData& HitData) const
{
	if (HitData.TargetCharacter == nullptr)
	{
		return;
	}

	FGameplayEventData EventData;
	EventData.EventTag = ADGameplayTags::Event_Defense_PerfectDodge;
	EventData.Instigator = HitData.InstigatorCharacter;
	EventData.Target = HitData.TargetCharacter;
	EventData.EventMagnitude = HitData.DamageScale;
	if (HitData.SourceActionTag.IsValid())
	{
		EventData.InstigatorTags.AddTag(HitData.SourceActionTag);
	}

	if (HitData.InstigatorCharacter != nullptr && HitData.InstigatorCharacter->GetADAbilitySystemComponent() != nullptr)
	{
		EventData.ContextHandle = HitData.InstigatorCharacter->GetADAbilitySystemComponent()->MakeEffectContext();
		EventData.ContextHandle.AddInstigator(HitData.InstigatorCharacter, HitData.InstigatorCharacter);
		EventData.ContextHandle.AddHitResult(HitData.HitResult, true);
	}

	UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(
		HitData.TargetCharacter,
		ADGameplayTags::Event_Defense_PerfectDodge,
		EventData);
}
