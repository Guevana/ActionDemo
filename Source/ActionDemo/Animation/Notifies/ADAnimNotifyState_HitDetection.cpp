#include "Animation/Notifies/ADAnimNotifyState_HitDetection.h"
#include "Animation/Notifies/ADMontageNotifySource.h"

#include "Character/Base/ADCharacterBase.h"
#include "Components/Combat/ADHitDetectionComponent.h"
#include "Components/SkeletalMeshComponent.h"

UADAnimNotifyState_HitDetection::UADAnimNotifyState_HitDetection()
{
	NotifyStateBehaviorFlags |= static_cast<uint8>(EAnimNotifyStateBehaviorFlags::NoMergeOnConcurrentPlay);
}

FString UADAnimNotifyState_HitDetection::GetNotifyName_Implementation() const
{
	return TEXT("AD Hit Detection");
}

void UADAnimNotifyState_HitDetection::NotifyBegin(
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

	if (UADHitDetectionComponent* HitDetectionComponent = FindHitDetectionComponent(MeshComp))
	{
		HitDetectionComponent->BeginHitWindow(
			EventReference.GetNotifyInstanceID(),
			Animation,
			HitProfile,
			MeshComp, this);
	}
}

void UADAnimNotifyState_HitDetection::NotifyTick(
	USkeletalMeshComponent* MeshComp,
	UAnimSequenceBase* Animation,
	float FrameDeltaTime,
	const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyTick(MeshComp, Animation, FrameDeltaTime, EventReference);

	if (UADHitDetectionComponent* HitDetectionComponent = FindHitDetectionComponent(MeshComp))
	{
		HitDetectionComponent->UpdateHitWindow(
			EventReference.GetNotifyInstanceID(),
			Animation,
			FrameDeltaTime);
	}
}

void UADAnimNotifyState_HitDetection::NotifyEnd(
	USkeletalMeshComponent* MeshComp,
	UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyEnd(MeshComp, Animation, EventReference);

	if (UADHitDetectionComponent* HitDetectionComponent = FindHitDetectionComponent(MeshComp))
	{
		HitDetectionComponent->EndHitWindow(EventReference.GetNotifyInstanceID(), Animation);
	}
}

UADHitDetectionComponent* UADAnimNotifyState_HitDetection::FindHitDetectionComponent(USkeletalMeshComponent* MeshComp) const
{
	AADCharacterBase* Character = ADMontageNotifySource::ResolveCharacter(MeshComp);
	if (Character == nullptr)
	{
		return nullptr;
	}

	return Character->GetHitDetectionComponent();
}
