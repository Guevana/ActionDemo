#include "Animation/Notifies/ADAnimNotifyState_ActionCancelWindow.h"

#include "Character/Base/ADCharacterBase.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Components/SkeletalMeshComponent.h"

FString UADAnimNotifyState_ActionCancelWindow::GetNotifyName_Implementation() const
{
	return TEXT("AD Action Cancel Window");
}

void UADAnimNotifyState_ActionCancelWindow::NotifyBegin(
	USkeletalMeshComponent* MeshComp,
	UAnimSequenceBase* Animation,
	float TotalDuration,
	const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

	if (MeshComp == nullptr)
	{
		return;
	}

	AADCharacterBase* Character = Cast<AADCharacterBase>(MeshComp->GetOwner());
	if (Character != nullptr && Character->GetCombatComponent() != nullptr)
	{
		Character->GetCombatComponent()->BeginActionCancelWindowFromNotify(Animation, EventReference.GetNotifyInstanceID());
	}
}

void UADAnimNotifyState_ActionCancelWindow::NotifyEnd(
	USkeletalMeshComponent* MeshComp,
	UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyEnd(MeshComp, Animation, EventReference);

	if (MeshComp == nullptr)
	{
		return;
	}

	AADCharacterBase* Character = Cast<AADCharacterBase>(MeshComp->GetOwner());
	if (Character != nullptr && Character->GetCombatComponent() != nullptr)
	{
		Character->GetCombatComponent()->EndActionCancelWindowFromNotify(Animation, EventReference.GetNotifyInstanceID());
	}
}
