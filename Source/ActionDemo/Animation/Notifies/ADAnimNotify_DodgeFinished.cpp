#include "Animation/Notifies/ADAnimNotify_DodgeFinished.h"

#include "Animation/Notifies/ADMontageNotifySource.h"
#include "AbilitySystemBlueprintLibrary.h"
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

	if (!ADMontageNotifySource::IsCurrent(MeshComp, Animation, EventReference) || !MeshComp->GetOwner())
	{
		return;
	}

	FGameplayEventData EventData;
	EventData.EventTag = ADGameplayTags::Event_Dodge_Finished;
	EventData.Instigator = MeshComp->GetOwner();
	EventData.Target = MeshComp->GetOwner();
	EventData.OptionalObject = Animation;

	UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(
		MeshComp->GetOwner(),
		ADGameplayTags::Event_Dodge_Finished,
		EventData);
}
