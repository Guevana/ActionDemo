#include "Animation/Notifies/ADAnimNotify_EnemyHitReaction.h"

#include "Animation/ActiveMontageInstanceScope.h"
#include "Animation/AnimMontage.h"
#include "Components/Combat/ADEnemyHitReactionComponent.h"
#include "Components/SkeletalMeshComponent.h"

FString UADAnimNotify_EnemyHitReaction::GetNotifyName_Implementation() const
{
	return FString::Printf(TEXT("AD Enemy Reaction %s"), *UEnum::GetValueAsString(Signal));
}

void UADAnimNotify_EnemyHitReaction::Notify(
	USkeletalMeshComponent* MeshComp,
	UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);
	if (MeshComp == nullptr || Signal == EADEnemyHitReactionAnimationSignal::None)
	{
		return;
	}
	const UE::Anim::FAnimNotifyMontageInstanceContext* MontageContext =
		EventReference.GetContextData<UE::Anim::FAnimNotifyMontageInstanceContext>();
	if (MontageContext == nullptr)
	{
		return;
	}
	if (UADEnemyHitReactionComponent* Component =
		MeshComp->GetOwner() != nullptr ? MeshComp->GetOwner()->FindComponentByClass<UADEnemyHitReactionComponent>() : nullptr)
	{
		Component->HandleAnimationSignal(Signal, Cast<UAnimMontage>(Animation), MontageContext->MontageInstanceID);
	}
}
