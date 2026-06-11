#include "Animation/Notifies/ADAnimNotify_AttackFinished.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Core/Tags/ADGameplayTags.h"
#include "Components/SkeletalMeshComponent.h"

FString UADAnimNotify_AttackFinished::GetNotifyName_Implementation() const
{
	return TEXT("AD Attack Finished");
}

void UADAnimNotify_AttackFinished::Notify(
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
	EventData.EventTag = ADGameplayTags::Event_Attack_Finished;
	EventData.Instigator = MeshComp->GetOwner();
	EventData.Target = MeshComp->GetOwner();
	EventData.OptionalObject = EventSourceObject;

	UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(
		MeshComp->GetOwner(),
		ADGameplayTags::Event_Attack_Finished,
		EventData);
}
