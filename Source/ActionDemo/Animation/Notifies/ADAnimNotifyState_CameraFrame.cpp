#include "Animation/Notifies/ADAnimNotifyState_CameraFrame.h"

#include "Character/Player/ADPlayerCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/CameraRigAsset.h"
#include "GameFramework/GameplayCameraComponent.h"

FString UADAnimNotifyState_CameraFrame::GetNotifyName_Implementation() const
{
	return TEXT("AD Camera Frame");
}

void UADAnimNotifyState_CameraFrame::NotifyBegin(
	USkeletalMeshComponent* MeshComp,
	UAnimSequenceBase* Animation,
	float TotalDuration,
	const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

	AADPlayerCharacter* PlayerCharacter = FindPlayerCharacter(MeshComp);
	if (PlayerCharacter == nullptr || PlayerCharacter->GetCameraComponent() == nullptr || CameraRig == nullptr)
	{
		return;
	}

	ActiveRigInstanceID = PlayerCharacter->GetCameraComponent()->StartGlobalCameraModifierRig(CameraRig.Get());

	if (bFreezeLookInput)
	{
		PlayerCharacter->SetLookInputLocked(true);
		bLookInputLockedByNotify = true;
	}
}

void UADAnimNotifyState_CameraFrame::NotifyEnd(
	USkeletalMeshComponent* MeshComp,
	UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyEnd(MeshComp, Animation, EventReference);

	AADPlayerCharacter* PlayerCharacter = FindPlayerCharacter(MeshComp);
	if (PlayerCharacter == nullptr || PlayerCharacter->GetCameraComponent() == nullptr)
	{
		return;
	}

	if (ActiveRigInstanceID.IsValid())
	{
		PlayerCharacter->GetCameraComponent()->StopCameraModifierRig(ActiveRigInstanceID, /*bImmediately=*/false);
		ActiveRigInstanceID = FCameraRigInstanceID();
	}

	if (bLookInputLockedByNotify)
	{
		PlayerCharacter->SetLookInputLocked(false);
		bLookInputLockedByNotify = false;
	}
}

AADPlayerCharacter* UADAnimNotifyState_CameraFrame::FindPlayerCharacter(USkeletalMeshComponent* MeshComp) const
{
	if (MeshComp == nullptr)
	{
		return nullptr;
	}
	return Cast<AADPlayerCharacter>(MeshComp->GetOwner());
}
