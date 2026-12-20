#include "Animation/Notifies/ADAnimNotify_CombatAudio.h"

#include "Animation/Notifies/ADMontageNotifySource.h"
#include "Character/Base/ADCharacterBase.h"
#include "Components/Audio/ADCombatAudioComponent.h"
#include "Components/SkeletalMeshComponent.h"

UADAnimNotify_CombatAudio::UADAnimNotify_CombatAudio()
{
}

FString UADAnimNotify_CombatAudio::GetNotifyName_Implementation() const
{
	return EventId == NAME_None
		? TEXT("AD Combat Audio")
		: FString::Printf(TEXT("AD Combat Audio: %s"), *EventId.ToString());
}

void UADAnimNotify_CombatAudio::Notify(
	USkeletalMeshComponent* MeshComp,
	UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);

	if (EventId == NAME_None || !ADMontageNotifySource::IsCurrentAttack(MeshComp, Animation, EventReference))
	{
		return;
	}
	auto* Character = CastChecked<AADCharacterBase>(MeshComp->GetOwner());
	if (UADCombatAudioComponent* AudioComponent = Character->GetCombatAudioComponent())
	{
		AudioComponent->PlayNotifyEvent(EventId, Animation);
	}
}
