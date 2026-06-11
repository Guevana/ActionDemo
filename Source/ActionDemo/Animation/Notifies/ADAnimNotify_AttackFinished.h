#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "ADAnimNotify_AttackFinished.generated.h"

/**
 * 攻击完成动画通知。
 * 在攻击动作逻辑完成点发送 GAS 事件，收刀动画可继续作为表现播放。
 */
UCLASS(meta = (DisplayName = "AD Attack Finished"))
class ACTIONDEMO_API UADAnimNotify_AttackFinished : public UAnimNotify
{
	GENERATED_BODY()

public:
	virtual FString GetNotifyName_Implementation() const override;

	virtual void Notify(
		USkeletalMeshComponent* MeshComp,
		UAnimSequenceBase* Animation,
		const FAnimNotifyEventReference& EventReference) override;
};
