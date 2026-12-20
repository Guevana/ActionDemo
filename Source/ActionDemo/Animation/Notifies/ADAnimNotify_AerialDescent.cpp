#include "Animation/Notifies/ADAnimNotify_AerialDescent.h"

#include "Animation/Notifies/ADMontageNotifySource.h"
#include "AbilitySystemBlueprintLibrary.h"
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
	if (!ADMontageNotifySource::IsCurrentAttack(MeshComp, Animation, EventReference) || !MeshComp->GetOwner())
	{
		return;
	}

	FGameplayEventData EventData;
	EventData.EventTag = ADGameplayTags::Event_Aerial_Descent;
	EventData.Instigator = MeshComp->GetOwner();
	EventData.Target = MeshComp->GetOwner();
	EventData.OptionalObject = Animation;
	UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(
		MeshComp->GetOwner(), ADGameplayTags::Event_Aerial_Descent, EventData);
}
