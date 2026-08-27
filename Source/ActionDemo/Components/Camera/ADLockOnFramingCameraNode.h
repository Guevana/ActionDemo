#pragma once

#include "CoreMinimal.h"
#include "Core/CameraNode.h"
#include "Core/CameraVariableReferences.h"
#include "ADLockOnFramingCameraNode.generated.h"

/**
 * 锁敌专用 Global Modifier Rig 节点。
 * 仅在目标中心离开安全区时把它钳回最近边界；不会在区内回中或平滑预跟随。
 */
UCLASS(BlueprintType, EditInlineNew, meta=(DisplayName="AD Lock-On Framing"))
class ACTIONDEMO_API UADLockOnFramingCameraNode : public UCameraNode
{
	GENERATED_BODY()

public:
	/** 由 LockOnControlComponent 每帧写入的锁定目标 ActorLocation。 */
	UPROPERTY(EditAnywhere, Category="Lock-On")
	FVector3dCameraVariableReference TargetLocation;

	UPROPERTY(EditAnywhere, Category="Lock-On|Safe Zone", meta=(ClampMin="0.0", ClampMax="1.0"))
	double SafeZoneLeft = 0.30;

	UPROPERTY(EditAnywhere, Category="Lock-On|Safe Zone", meta=(ClampMin="0.0", ClampMax="1.0"))
	double SafeZoneTop = 0.32;

	UPROPERTY(EditAnywhere, Category="Lock-On|Safe Zone", meta=(ClampMin="0.0", ClampMax="1.0"))
	double SafeZoneRight = 0.70;

	UPROPERTY(EditAnywhere, Category="Lock-On|Safe Zone", meta=(ClampMin="0.0", ClampMax="1.0"))
	double SafeZoneBottom = 0.68;

	/** 相对本次锁定开始时的自动 Pitch 累积偏移上限（度）。 */
	UPROPERTY(EditAnywhere, Category="Lock-On", meta=(ClampMin="0.0", UIMin="0.0"))
	double MaxPitchOffset = 20.0;

protected:
	virtual void OnBuild(FCameraObjectBuildContext& BuildContext) override;
	virtual FCameraNodeEvaluatorPtr OnBuildEvaluator(FCameraNodeEvaluatorBuilder& Builder) const override;
};
