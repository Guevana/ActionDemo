#pragma once

#include "Animation/AnimNotifies/AnimNotify.h"
#include "ADAnimNotify_CombatVFX.generated.h"

UCLASS(meta=(DisplayName="AD Combat VFX"))
class ACTIONDEMO_API UADAnimNotify_CombatVFX : public UAnimNotify
{
	GENERATED_BODY()
public:
	virtual FString GetNotifyName_Implementation() const override;
	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="ActionDemo|VFX")
	FName EventId;
};
