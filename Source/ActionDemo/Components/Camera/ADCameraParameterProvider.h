#pragma once

#include "CoreMinimal.h"
#include "GameFramework/BlueprintCameraEvaluationDataRef.h"
#include "ADCameraParameterProvider.generated.h"

class AADPlayerCharacter;
class UAnimSequenceBase;
class UCameraRigAsset;

/** 动作相机动态参数计算所需的运行时上下文。 */
USTRUCT(BlueprintType)
struct ACTIONDEMO_API FADCameraParameterUpdateContext
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Camera")
	TObjectPtr<AADPlayerCharacter> PlayerCharacter;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Camera")
	TObjectPtr<UAnimSequenceBase> SourceAnimation;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Camera")
	TObjectPtr<UCameraRigAsset> CameraRig;

	/** 写入此 Evaluation Data；Blueprint 使用对应 Rig 的 Set Camera Rig Parameters 节点。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Camera")
	FBlueprintCameraEvaluationDataRef CameraData;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Camera")
	float DeltaTime = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Camera")
	float ElapsedTime = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Camera")
	float TotalDuration = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Camera")
	float NormalizedTime = 0.0f;
};

/**
 * 动作相机动态参数提供者。
 * 每个 Camera Frame 创建独立实例；可在蓝图或 C++ 中按运行时事实逐帧计算并写入 Rig 参数。
 */
UCLASS(Abstract, Blueprintable)
class ACTIONDEMO_API UADCameraParameterProvider : public UObject
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, Category = "ActionDemo|Camera")
	void OnCameraFrameStarted(const FADCameraParameterUpdateContext& Context);

	UFUNCTION(BlueprintNativeEvent, Category = "ActionDemo|Camera")
	void UpdateCameraParameters(const FADCameraParameterUpdateContext& Context);

	UFUNCTION(BlueprintNativeEvent, Category = "ActionDemo|Camera")
	void OnCameraFrameEnded(const FADCameraParameterUpdateContext& Context);
};
