#include "Animation/Notifies/ADAnimNotifyState_CameraFrame.h"

#include "Character/Player/ADPlayerCharacter.h"
#include "Components/Camera/ADCombatCameraComponent.h"
#include "Components/SkeletalMeshComponent.h"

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
	if (PlayerCharacter == nullptr || PlayerCharacter->GetCombatCameraComponent() == nullptr)
	{
		return;
	}

	PlayerCharacter->GetCombatCameraComponent()->BeginCameraFrame(
		EventReference.GetNotifyInstanceID(),
		Animation,
		CameraRig.Get(),
		ParameterProviderClass,
		TotalDuration,
		bFreezeLookInput,
		OrderKey);
}

void UADAnimNotifyState_CameraFrame::NotifyEnd(
	USkeletalMeshComponent* MeshComp,
	UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyEnd(MeshComp, Animation, EventReference);

	AADPlayerCharacter* PlayerCharacter = FindPlayerCharacter(MeshComp);
	if (PlayerCharacter == nullptr || PlayerCharacter->GetCombatCameraComponent() == nullptr)
	{
		return;
	}

	PlayerCharacter->GetCombatCameraComponent()->EndCameraFrame(
		EventReference.GetNotifyInstanceID(),
		Animation,
		/*bImmediately=*/false);
}

void UADAnimNotifyState_CameraFrame::NotifyTick(
	USkeletalMeshComponent* MeshComp,
	UAnimSequenceBase* Animation,
	float FrameDeltaTime,
	const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyTick(MeshComp, Animation, FrameDeltaTime, EventReference);

	AADPlayerCharacter* PlayerCharacter = FindPlayerCharacter(MeshComp);
	if (PlayerCharacter != nullptr && PlayerCharacter->GetCombatCameraComponent() != nullptr)
	{
		PlayerCharacter->GetCombatCameraComponent()->UpdateCameraFrame(
			EventReference.GetNotifyInstanceID(),
			Animation,
			FrameDeltaTime);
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
