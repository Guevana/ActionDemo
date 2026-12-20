#include "Animation/Notifies/ADAnimNotifyState_CombatSequence.h"
#include "Animation/Notifies/ADMontageNotifySource.h"

#include "Animation/AnimNotifyQueue.h"
#include "Animation/AnimTypes.h"
#include "Character/Player/ADPlayerCharacter.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Components/SkeletalMeshComponent.h"

UADAnimNotifyState_CombatSequence::UADAnimNotifyState_CombatSequence()
{
	NotifyStateBehaviorFlags |= static_cast<uint8>(EAnimNotifyStateBehaviorFlags::NoMergeOnConcurrentPlay);
}

FString UADAnimNotifyState_CombatSequence::GetNotifyName_Implementation() const
{
	return TEXT("AD Combat Sequence");
}

void UADAnimNotifyState_CombatSequence::NotifyBegin(
	USkeletalMeshComponent* MeshComp,
	UAnimSequenceBase* Animation,
	float TotalDuration,
	const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);
	if (!ADMontageNotifySource::IsCurrentAttack(MeshComp, Animation, EventReference))
	{
		return;
	}

	AADPlayerCharacter* PlayerCharacter = FindPlayerCharacter(MeshComp);
	if (PlayerCharacter == nullptr || PlayerCharacter->GetCombatSequenceComponent() == nullptr)
	{
		return;
	}
	const FAnimNotifyEvent* NotifyEvent = EventReference.GetNotify();
	PlayerCharacter->GetCombatSequenceComponent()->BeginCombatSequence(
		EventReference.GetNotifyInstanceID(),
		Animation,
		Sequence,
		NotifyEvent != nullptr ? NotifyEvent->GetTriggerTime() : 0.0f,
		TotalDuration,
		OriginPolicy,
		bHideCombatHUD,
		bFreezeLookInput,
		bIgnoreMovementInput,
		bCompensateOwnerTimeDilation);
}

void UADAnimNotifyState_CombatSequence::NotifyTick(
	USkeletalMeshComponent* MeshComp,
	UAnimSequenceBase* Animation,
	float FrameDeltaTime,
	const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyTick(MeshComp, Animation, FrameDeltaTime, EventReference);
	if (AADPlayerCharacter* PlayerCharacter = FindPlayerCharacter(MeshComp);
		PlayerCharacter != nullptr && PlayerCharacter->GetCombatSequenceComponent() != nullptr)
	{
		const FADCombatSnapshot Snapshot = PlayerCharacter->GetCombatComponent() != nullptr
			? PlayerCharacter->GetCombatComponent()->GetCombatSnapshot()
			: FADCombatSnapshot();
		PlayerCharacter->GetCombatSequenceComponent()->UpdateCombatSequence(
			EventReference.GetNotifyInstanceID(), Animation,
			Snapshot.CurrentActionTag, Snapshot.CurrentActionSerial);
	}
}

void UADAnimNotifyState_CombatSequence::NotifyEnd(
	USkeletalMeshComponent* MeshComp,
	UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyEnd(MeshComp, Animation, EventReference);
	if (AADPlayerCharacter* PlayerCharacter = FindPlayerCharacter(MeshComp);
		PlayerCharacter != nullptr && PlayerCharacter->GetCombatSequenceComponent() != nullptr)
	{
		const FADCombatSnapshot Snapshot = PlayerCharacter->GetCombatComponent() != nullptr
			? PlayerCharacter->GetCombatComponent()->GetCombatSnapshot()
			: FADCombatSnapshot();
		PlayerCharacter->GetCombatSequenceComponent()->EndCombatSequence(
			EventReference.GetNotifyInstanceID(), Animation,
			Snapshot.CurrentActionTag, Snapshot.CurrentActionSerial);
	}
}

AADPlayerCharacter* UADAnimNotifyState_CombatSequence::FindPlayerCharacter(USkeletalMeshComponent* MeshComp) const
{
	return Cast<AADPlayerCharacter>(ADMontageNotifySource::ResolveCharacter(MeshComp));
}
