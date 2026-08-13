// Fill out your copyright notice in the Description page of Project Settings.


#include "Animation/Notifies/ADAnimNotify_DodgeFinished.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Core/Tags/ADGameplayTags.h"
#include "Components/SkeletalMeshComponent.h"

FString UADAnimNotify_DodgeFinished::GetNotifyName_Implementation() const
{
	return TEXT("AD Dodge Finished");
}

void UADAnimNotify_DodgeFinished::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);

	if (MeshComp == nullptr || MeshComp->GetOwner() == nullptr)
	{
		return;
	}

	UObject* EventSourceObject = Animation;
	if (UAnimInstance* AnimInstance = MeshComp->GetAnimInstance())
	{
		if (UAnimMontage* ActiveMontage = AnimInstance->GetCurrentActiveMontage())
		{
			EventSourceObject = ActiveMontage;
		}
	}

	FGameplayEventData EventData;
	EventData.EventTag = ADGameplayTags::Event_Dodge_Finished;
	EventData.Instigator = MeshComp->GetOwner();
	EventData.Target = MeshComp->GetOwner();
	EventData.OptionalObject = EventSourceObject;

	UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(
		MeshComp->GetOwner(),
		ADGameplayTags::Event_Dodge_Finished,
		EventData);
}
