#pragma once
#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "ADAnimNotifyState_AttackArmor.generated.h"

UCLASS(meta=(DisplayName="AD Attack Armor"))
class ACTIONDEMO_API UADAnimNotifyState_AttackArmor : public UAnimNotifyState
{
	GENERATED_BODY()
public:
	UADAnimNotifyState_AttackArmor();
	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
};
