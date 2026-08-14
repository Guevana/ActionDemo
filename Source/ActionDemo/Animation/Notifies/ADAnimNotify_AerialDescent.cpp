#include "Animation/Notifies/ADAnimNotify_AerialDescent.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/Tags/ADGameplayTags.h"

FString UADAnimNotify_AerialDescent::GetNotifyName_Implementation() const
{
	return TEXT("AD Aerial Descent");
}

void UADAnimNotify_AerialDescent::Notify(
	USkeletalMeshComponent* MeshComp,
	UAnimSequenceBase* Animation,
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
	EventData.EventTag = ADGameplayTags::Event_Aerial_Descent;
	EventData.Instigator = MeshComp->GetOwner();
	EventData.Target = MeshComp->GetOwner();
	EventData.OptionalObject = EventSourceObject;
	UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(
		MeshComp->GetOwner(), ADGameplayTags::Event_Aerial_Descent, EventData);
}
