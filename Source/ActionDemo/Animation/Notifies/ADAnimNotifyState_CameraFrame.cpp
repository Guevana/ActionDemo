#include "Animation/Notifies/ADAnimNotifyState_CameraFrame.h"
#include "Animation/Notifies/ADMontageNotifySource.h"

#include "Character/Player/ADPlayerCharacter.h"
#include "Components/Camera/ADCombatCameraComponent.h"
#include "Components/SkeletalMeshComponent.h"

UADAnimNotifyState_CameraFrame::UADAnimNotifyState_CameraFrame()
{
	NotifyStateBehaviorFlags |= static_cast<uint8>(EAnimNotifyStateBehaviorFlags::NoMergeOnConcurrentPlay);
}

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
	if (!ADMontageNotifySource::IsCurrentAttack(MeshComp, Animation, EventReference))
	{
		return;
	}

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
	const FAnimNotifyEvent* Event = EventReference.GetNotify();
	if (Event && PlayerCharacter && PlayerCharacter->GetCombatCameraComponent()
		&& ADMontageNotifySource::IsCurrentAttack(MeshComp, Animation, EventReference))
	{
		const auto* Montage = CastChecked<UAnimMontage>(Animation);
		const float Position = MeshComp->GetAnimInstance()->Montage_GetPosition(Montage);
		PlayerCharacter->GetCombatCameraComponent()->UpdateCameraFrame(
			EventReference.GetNotifyInstanceID(), Animation, Position - Event->GetTriggerTime());
	}
}

AADPlayerCharacter* UADAnimNotifyState_CameraFrame::FindPlayerCharacter(USkeletalMeshComponent* MeshComp) const
{
	if (MeshComp == nullptr)
	{
		return nullptr;
	}
	return Cast<AADPlayerCharacter>(ADMontageNotifySource::ResolveCharacter(MeshComp));
}
