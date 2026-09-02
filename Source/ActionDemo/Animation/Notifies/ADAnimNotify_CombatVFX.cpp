#include "Animation/Notifies/ADAnimNotify_CombatVFX.h"

#include "Character/Base/ADCharacterBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/VFX/ADCombatVFXComponent.h"
#if WITH_EDITOR
#include "Components/VFX/ADCombatVFXPreview.h"
#endif

FString UADAnimNotify_CombatVFX::GetNotifyName_Implementation() const
{
	return EventId.IsNone() ? TEXT("AD Combat VFX") : FString::Printf(TEXT("AD Combat VFX: %s"), *EventId.ToString());
}

void UADAnimNotify_CombatVFX::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);
#if WITH_EDITOR
	if (ADCombatVFXPreview::IsPreviewMesh(MeshComp))
	{
		ADCombatVFXPreview::PlayBurst(MeshComp, Animation, PreviewProfile, EventId);
		return;
	}
#endif
	AADCharacterBase* Character = MeshComp ? Cast<AADCharacterBase>(MeshComp->GetOwner()) : nullptr;
	if (Character && Character->GetCombatVFXComponent()) Character->GetCombatVFXComponent()->PlayNotifyBurst(EventId, Animation);
}
