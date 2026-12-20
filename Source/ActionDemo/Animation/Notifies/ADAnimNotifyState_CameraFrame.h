#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "ADAnimNotifyState_CameraFrame.generated.h"

class AADPlayerCharacter;
class UADCameraParameterProvider;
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
	UADAnimNotifyState_CameraFrame();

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

	virtual void NotifyTick(
		USkeletalMeshComponent* MeshComp,
		UAnimSequenceBase* Animation,
		float FrameDeltaTime,
		const FAnimNotifyEventReference& EventReference) override;

	/** 本窗口内以 Modifier 层叠加的相机 Rig。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ActionDemo|Camera")
	TObjectPtr<UCameraRigAsset> CameraRig;

	/** 可选的逐帧参数计算器；实例通过 CameraData 向 Rig 动态传参。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ActionDemo|Camera")
	TSubclassOf<UADCameraParameterProvider> ParameterProviderClass;

	/** Modifier 层内的求值顺序；数值较大的 Rig 后应用。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ActionDemo|Camera")
	int32 OrderKey = 0;

	/** 本窗口内是否冻结玩家视角输入（大招特写）。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ActionDemo|Camera")
	bool bFreezeLookInput = false;

protected:
	AADPlayerCharacter* FindPlayerCharacter(USkeletalMeshComponent* MeshComp) const;
};
