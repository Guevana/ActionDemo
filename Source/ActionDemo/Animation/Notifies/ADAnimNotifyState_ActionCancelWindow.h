#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "ADAnimNotifyState_ActionCancelWindow.generated.h"

/**
 * 动作取消窗口动画通知状态。
 * 用于闪避、技能、特殊动作等广义取消时机，不触发连段预输入。
 */
UCLASS(meta = (DisplayName = "AD Action Cancel Window"))
class ACTIONDEMO_API UADAnimNotifyState_ActionCancelWindow : public UAnimNotifyState
{
	GENERATED_BODY()

public:
	UADAnimNotifyState_ActionCancelWindow();

	virtual FString GetNotifyName_Implementation() const override;

	virtual void NotifyBegin(
		USkeletalMeshComponent* MeshComp,
		UAnimSequenceBase* Animation,
		float TotalDuration,
		const FAnimNotifyEventReference& EventReference) override;

	virtual void NotifyEnd(
		USkeletalMeshComponent* MeshComp,
		UAnimSequenceBase* Animation,
		const FAnimNotifyEventReference& EventReference) override;
};
