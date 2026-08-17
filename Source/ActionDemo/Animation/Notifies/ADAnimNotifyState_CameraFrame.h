#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "Core/CameraRigInstanceID.h"
#include "ADAnimNotifyState_CameraFrame.generated.h"

class AADPlayerCharacter;
class UCameraRigAsset;

/**
 * 相机表现通知状态。
 * 在 Montage 时间轴上的一段区间内，以 Modifier 层叠加一个相机 rig（连段镜头/大招特写/震屏），
 * 区间结束停用；可选冻结视角输入。一段 Montage 可放多个本通知，各自独立。
 */
UCLASS(meta = (DisplayName = "AD Camera Frame"))
class ACTIONDEMO_API UADAnimNotifyState_CameraFrame : public UAnimNotifyState
{
	GENERATED_BODY()

public:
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

	/** 本窗口内以 Modifier 层叠加的相机 rig。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ActionDemo|Camera")
	TObjectPtr<UCameraRigAsset> CameraRig;

	/** 本窗口内是否冻结玩家视角输入（大招特写）。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ActionDemo|Camera")
	bool bFreezeLookInput = false;

protected:
	AADPlayerCharacter* FindPlayerCharacter(USkeletalMeshComponent* MeshComp) const;

	// 运行时状态（非序列化）：单角色单动作假设下安全，NotifyBegin 总会先于 NotifyEnd 覆写。
	FCameraRigInstanceID ActiveRigInstanceID;
	bool bLookInputLockedByNotify = false;
};
