#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "Character/Enemy/ADEnemyHitReactionTypes.h"
#include "ADAnimNotify_EnemyHitReaction.generated.h"

/** 敌人受击动作段完成通知；必须来自当前登记的 Montage 实例。 */
UCLASS(meta = (DisplayName = "AD Enemy Hit Reaction"))
class ACTIONDEMO_API UADAnimNotify_EnemyHitReaction : public UAnimNotify
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|Enemy|HitReaction")
	EADEnemyHitReactionAnimationSignal Signal = EADEnemyHitReactionAnimationSignal::None;

	virtual FString GetNotifyName_Implementation() const override;
	virtual void Notify(
		USkeletalMeshComponent* MeshComp,
		UAnimSequenceBase* Animation,
		const FAnimNotifyEventReference& EventReference) override;
};
