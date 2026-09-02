#include "Animation/Notifies/ADAnimNotifyState_CombatVFX.h"

#include "Character/Base/ADCharacterBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/VFX/ADCombatVFXComponent.h"
#if WITH_EDITOR
#include "Components/VFX/ADCombatVFXPreview.h"
#endif

FString UADAnimNotifyState_CombatVFX::GetNotifyName_Implementation() const
{
	return EventId.IsNone() ? TEXT("AD Combat VFX Window") : FString::Printf(TEXT("AD Combat VFX Window: %s"), *EventId.ToString());
}

void UADAnimNotifyState_CombatVFX::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);
#if WITH_EDITOR
	if (ADCombatVFXPreview::IsPreviewMesh(MeshComp))
	{
		ADCombatVFXPreview::BeginWindow(MeshComp, Animation, PreviewProfile, EventId, EventReference.GetNotifyInstanceID());
		return;
	}
#endif
	AADCharacterBase* Character = MeshComp ? Cast<AADCharacterBase>(MeshComp->GetOwner()) : nullptr;
	if (Character && Character->GetCombatVFXComponent()) Character->GetCombatVFXComponent()->BeginNotifyWindow(EventId, Animation, EventReference.GetNotifyInstanceID());
}

void UADAnimNotifyState_CombatVFX::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyEnd(MeshComp, Animation, EventReference);
#if WITH_EDITOR
	if (ADCombatVFXPreview::IsPreviewMesh(MeshComp))
	{
		ADCombatVFXPreview::EndWindow(MeshComp, EventId, EventReference.GetNotifyInstanceID());
		return;
	}
#endif
	AADCharacterBase* Character = MeshComp ? Cast<AADCharacterBase>(MeshComp->GetOwner()) : nullptr;
	if (Character && Character->GetCombatVFXComponent()) Character->GetCombatVFXComponent()->EndNotifyWindow(EventId, Animation, EventReference.GetNotifyInstanceID());
}
