#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "ADAnimNotifyState_ComboWindow.generated.h"

/**
 * 连段窗口动画通知状态。
 * 只表示当前动作可以衔接下一连段，不表示任意技能/闪避取消窗口。
 */
UCLASS(meta = (DisplayName = "AD Combo Window"))
class ACTIONDEMO_API UADAnimNotifyState_ComboWindow : public UAnimNotifyState
{
	GENERATED_BODY()

public:
	UADAnimNotifyState_ComboWindow();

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
