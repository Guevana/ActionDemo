#include "Animation/Notifies/ADAnimNotifyState_ComboWindow.h"

#include "Character/Base/ADCharacterBase.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Components/SkeletalMeshComponent.h"

FString UADAnimNotifyState_ComboWindow::GetNotifyName_Implementation() const
{
	return TEXT("AD Combo Window");
}

void UADAnimNotifyState_ComboWindow::NotifyBegin(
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
		Character->GetCombatComponent()->BeginComboWindowFromNotify(Animation, EventReference.GetNotifyInstanceID());
	}
}

void UADAnimNotifyState_ComboWindow::NotifyEnd(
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
		Character->GetCombatComponent()->EndComboWindowFromNotify(Animation, EventReference.GetNotifyInstanceID());
	}
}
