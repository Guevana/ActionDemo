#include "Animation/Notifies/ADAnimNotifyState_CombatVFX.h"
#include "Animation/Notifies/ADMontageNotifySource.h"

#include "Character/Base/ADCharacterBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/VFX/ADCombatVFXComponent.h"
#if WITH_EDITOR
#include "Components/VFX/ADCombatVFXPreview.h"
#endif

UADAnimNotifyState_CombatVFX::UADAnimNotifyState_CombatVFX()
{
	NotifyStateBehaviorFlags |= static_cast<uint8>(EAnimNotifyStateBehaviorFlags::NoMergeOnConcurrentPlay);
}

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
	if (!ADMontageNotifySource::IsCurrentAttack(MeshComp, Animation, EventReference))
	{
		return;
	}
	AADCharacterBase* Character = ADMontageNotifySource::ResolveCharacter(MeshComp);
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
	AADCharacterBase* Character = ADMontageNotifySource::ResolveCharacter(MeshComp);
	if (Character && Character->GetCombatVFXComponent()) Character->GetCombatVFXComponent()->EndNotifyWindow(EventId, Animation, EventReference.GetNotifyInstanceID());
}
