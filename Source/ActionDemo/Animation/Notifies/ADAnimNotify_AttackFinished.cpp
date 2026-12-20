#include "Animation/Notifies/ADAnimNotify_AttackFinished.h"

#include "Animation/ActiveMontageInstanceScope.h"
#include "Animation/AnimNotifyQueue.h"
#include "Animation/AnimSequenceBase.h"
#include "Character/Base/ADCharacterBase.h"
#include "Components/Combat/ADCombatComponent.h"
#include "AbilitySystemBlueprintLibrary.h"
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

	const auto* Character = MeshComp ? Cast<AADCharacterBase>(MeshComp->GetOwner()) : nullptr;
	const auto* Context = EventReference.GetContextData<UE::Anim::FAnimNotifyMontageInstanceContext>();
	if (!Character || MeshComp != Character->GetMesh() || !Context || !Character->GetCombatComponent()
		|| !Character->GetCombatComponent()->IsCurrentActionPlayback(Animation, Context->MontageInstanceID))
	{
		return;
	}

	FGameplayEventData EventData;
	EventData.EventTag = ADGameplayTags::Event_Attack_Finished;
	EventData.Instigator = MeshComp->GetOwner();
	EventData.Target = MeshComp->GetOwner();
	EventData.OptionalObject = Animation;

	UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(
		MeshComp->GetOwner(),
		ADGameplayTags::Event_Attack_Finished,
		EventData);
}
