#include "Animation/Notifies/ADAnimNotifyState_ComboWindow.h"
#include "Animation/Notifies/ADMontageNotifySource.h"

#include "Character/Base/ADCharacterBase.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Components/SkeletalMeshComponent.h"

UADAnimNotifyState_ComboWindow::UADAnimNotifyState_ComboWindow()
{
	NotifyStateBehaviorFlags |= static_cast<uint8>(EAnimNotifyStateBehaviorFlags::NoMergeOnConcurrentPlay);
}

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
	if (!ADMontageNotifySource::IsCurrentAttack(MeshComp, Animation, EventReference))
	{
		return;
	}

	AADCharacterBase* Character = ADMontageNotifySource::ResolveCharacter(MeshComp);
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

	AADCharacterBase* Character = ADMontageNotifySource::ResolveCharacter(MeshComp);
	if (Character != nullptr && Character->GetCombatComponent() != nullptr)
	{
		Character->GetCombatComponent()->EndComboWindowFromNotify(Animation, EventReference.GetNotifyInstanceID());
	}
}
