#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "ADAnimNotify_AerialDescent.generated.h"

/** 标记空中攻击段结束并进入不可重新起连的根运动下坠尾段。 */
UCLASS(meta=(DisplayName="AD Aerial Descent"))
class ACTIONDEMO_API UADAnimNotify_AerialDescent : public UAnimNotify
{
	GENERATED_BODY()

public:
	virtual FString GetNotifyName_Implementation() const override;
	virtual void Notify(
		USkeletalMeshComponent* MeshComp,
		UAnimSequenceBase* Animation,
		const FAnimNotifyEventReference& EventReference) override;
};
