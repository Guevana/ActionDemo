#pragma once

#include "Core/RootCameraNode.h"
#include "Services/CameraModifierService.h"

namespace ADCameraFrameRig
{
inline FCameraRigInstanceID Activate(
	UE::Cameras::FRootCameraNodeEvaluator& RootEvaluator,
	TSharedPtr<const UE::Cameras::FCameraEvaluationContext> EvaluationContext,
	const UCameraRigAsset* CameraRig,
	int32 OrderKey)
{
	UE::Cameras::FActivateCameraRigParams Params;
	Params.EvaluationContext = EvaluationContext;
	Params.CameraRig = CameraRig;
	Params.Layer = ECameraRigLayer::Global;
	Params.OrderKey = UE::Cameras::FCameraModifierService::GetFirstBlendStackOrderKey() + OrderKey;
	// 每个通知拥有独立实例；默认 Modifier API 会拒绝仍活跃或淡出中的同 Rig。
	Params.bForceActivate = true;
	return RootEvaluator.ActivateCameraRig(Params);
}
}
