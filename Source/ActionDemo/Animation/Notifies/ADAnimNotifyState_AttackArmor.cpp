#include "Animation/Notifies/ADAnimNotifyState_AttackArmor.h"
#include "Animation/Notifies/ADMontageNotifySource.h"
#include "Character/Enemy/ADEnemyCharacter.h"
#include "Components/Combat/ADEnemyHitReactionComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/ActiveMontageInstanceScope.h"

UADAnimNotifyState_AttackArmor::UADAnimNotifyState_AttackArmor()
{
	NotifyStateBehaviorFlags |= static_cast<uint8>(EAnimNotifyStateBehaviorFlags::NoMergeOnConcurrentPlay);
}

void UADAnimNotifyState_AttackArmor::NotifyBegin(USkeletalMeshComponent* Mesh, UAnimSequenceBase* Animation, float Duration, const FAnimNotifyEventReference& Ref)
{
	Super::NotifyBegin(Mesh, Animation, Duration, Ref);
	const auto* MontageContext = Ref.GetContextData<UE::Anim::FAnimNotifyMontageInstanceContext>();
	if (auto* Enemy = Cast<AADEnemyCharacter>(ADMontageNotifySource::ResolveCharacter(Mesh)); Enemy && MontageContext)
		Enemy->GetEnemyHitReactionComponent()->BeginArmorWindow(Animation, Ref.GetNotifyInstanceID(), MontageContext->MontageInstanceID);
}
void UADAnimNotifyState_AttackArmor::NotifyEnd(USkeletalMeshComponent* Mesh, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& Ref)
{
	Super::NotifyEnd(Mesh, Animation, Ref);
	if (auto* Enemy = Cast<AADEnemyCharacter>(ADMontageNotifySource::ResolveCharacter(Mesh)))
		Enemy->GetEnemyHitReactionComponent()->EndArmorWindow(Animation, Ref.GetNotifyInstanceID());
}
