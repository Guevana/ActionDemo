#pragma once

#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "ADAnimNotifyState_CombatVFX.generated.h"

UCLASS(meta=(DisplayName="AD Combat VFX Window"))
class ACTIONDEMO_API UADAnimNotifyState_CombatVFX : public UAnimNotifyState
{
	GENERATED_BODY()
public:
	virtual FString GetNotifyName_Implementation() const override;
	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="ActionDemo|VFX")
	FName EventId;
};
