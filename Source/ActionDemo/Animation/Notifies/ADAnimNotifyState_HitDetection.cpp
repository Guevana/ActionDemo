#include "Animation/Notifies/ADAnimNotifyState_HitDetection.h"

#include "Character/Base/ADCharacterBase.h"
#include "Components/Combat/ADHitDetectionComponent.h"
#include "Components/SkeletalMeshComponent.h"

UADAnimNotifyState_HitDetection::UADAnimNotifyState_HitDetection()
{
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
	if (MeshComp == nullptr)
	{
		return nullptr;
	}

	AADCharacterBase* Character = Cast<AADCharacterBase>(MeshComp->GetOwner());
	if (Character == nullptr)
	{
		return nullptr;
	}

	return Character->GetHitDetectionComponent();
}
