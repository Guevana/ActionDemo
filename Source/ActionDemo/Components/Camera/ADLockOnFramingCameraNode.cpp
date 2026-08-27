#include "Components/Camera/ADLockOnFramingCameraNode.h"

#include "Components/Camera/ADLockOnFramingMath.h"
#include "Build/CameraObjectBuildContext.h"
#include "Core/CameraNodeEvaluator.h"
#include "Core/CameraNodeEvaluatorBuilder.h"
#include "Core/CameraVariableAssets.h"
#include "Core/CameraVariableTable.h"
#include "Core/CameraEvaluationContext.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Math/CameraPoseMath.h"

namespace UE::Cameras
{
	class FADLockOnFramingCameraNodeEvaluator : public FCameraNodeEvaluator
	{
		UE_DECLARE_CAMERA_NODE_EVALUATOR_EX(ACTIONDEMO_API, FADLockOnFramingCameraNodeEvaluator, FCameraNodeEvaluator)

	protected:
		virtual void OnRun(const FCameraNodeEvaluationParams& Params, FCameraNodeEvaluationResult& OutResult) override
		{
			const UADLockOnFramingCameraNode* Node = GetCameraNodeAs<UADLockOnFramingCameraNode>();
			FVector3d TargetLocation;
			if (!Node->TargetLocation.VariableID.IsValid() ||
				!OutResult.VariableTable.TryGetValue(Node->TargetLocation.VariableID, TargetLocation))
			{
				return;
			}

			// 先应用已累计的偏移；本帧所有投影都以实际输出镜头为基准。
			// 旋转围绕玩家位置进行，从而保持玩家在镜头中的相对构图位置。
			FCameraPose LastShotPose = OutResult.CameraPose;
			ApplyPanningAroundPlayer(LastShotPose, ResolvePlayerPivot(Params, OutResult.CameraPose));

			const FMatrix ViewProjectionMatrix = FCameraPoseMath::BuildViewProjectionMatrix(LastShotPose, Params.EvaluationContext);
			const TOptional<FVector2d> ProjectedScreenPosition =
				FCameraPoseMath::ProjectToScreen(ViewProjectionMatrix, TargetLocation, true);
			if (!ProjectedScreenPosition.IsSet())
			{
				return;
			}
			const FVector2d ScreenPosition = ProjectedScreenPosition.GetValue();

			const FADLockOnScreenSafeZone SafeZone{
				Node->SafeZoneLeft,
				Node->SafeZoneTop,
				Node->SafeZoneRight,
				Node->SafeZoneBottom};
			const FVector2d DesiredScreenPosition = FADLockOnFramingMath::ClampToSafeZone(ScreenPosition, SafeZone);
			if (!DesiredScreenPosition.Equals(ScreenPosition, UE_DOUBLE_SMALL_NUMBER))
			{
				const FMatrix LocalViewProjectionMatrix =
					FCameraPoseMath::BuildLocalViewProjectionMatrix(LastShotPose, Params.EvaluationContext);
				const FMatrix InverseViewProjectionMatrix = LocalViewProjectionMatrix.InverseFast();
				const FRay3d TargetAim = FCameraPoseMath::UnprojectFromScreen(InverseViewProjectionMatrix, ScreenPosition);
				const FRay3d DesiredAim = FCameraPoseMath::UnprojectFromScreen(InverseViewProjectionMatrix, DesiredScreenPosition);
				// Desired->Current 的反向旋转让目标从当前屏幕位置回到期望边界，且不引入 Roll。
				FRotator3d Correction = TargetAim.Direction.Rotation() - DesiredAim.Direction.Rotation();
				Correction.Normalize();
				Correction.Roll = 0.0;
				PanningRotation = FADLockOnFramingMath::AccumulateWithPitchLimit(
					PanningRotation,
					Correction,
					Node->MaxPitchOffset);
			}

			ApplyPanningAroundPlayer(OutResult.CameraPose, ResolvePlayerPivot(Params, OutResult.CameraPose));
		}

	private:
		FVector3d ResolvePlayerPivot(const FCameraNodeEvaluationParams& Params, const FCameraPose& CameraPose) const
		{
			if (Params.EvaluationContext.IsValid())
			{
				if (const APlayerController* PlayerController = Params.EvaluationContext->GetPlayerController())
				{
					if (const APawn* PlayerPawn = PlayerController->GetPawn())
					{
						return PlayerPawn->GetActorLocation();
					}
				}
			}

			// 编辑器预览没有 PlayerController 时，退回基础镜头的目标点，避免再绕世界原点旋转。
			return CameraPose.GetTarget();
		}

		void ApplyPanningAroundPlayer(FCameraPose& CameraPose, const FVector3d& PivotLocation) const
		{
			const FRotator3d SafePanningRotation(PanningRotation.Pitch, PanningRotation.Yaw, 0.0);
			const FQuat4d PanningQuaternion = SafePanningRotation.Quaternion();
			const FVector3d OffsetFromPlayer = CameraPose.GetLocation() - PivotLocation;
			CameraPose.SetLocation(PivotLocation + PanningQuaternion.RotateVector(OffsetFromPlayer));

			// 避免四元数复合将 Yaw/Pitch 投影成 Roll；只保留基础 Rig 本来就拥有的 Roll。
			const FRotator3d BaseRotation = CameraPose.GetRotation();
			FRotator3d NewRotation(
				BaseRotation.Pitch + SafePanningRotation.Pitch,
				BaseRotation.Yaw + SafePanningRotation.Yaw,
				BaseRotation.Roll);
			NewRotation.Normalize();
			NewRotation.Roll = BaseRotation.Roll;
			CameraPose.SetRotation(NewRotation);
		}

		/** Evaluator 随 Rig 生命周期创建；重启 Rig 即重置本次锁敌的 Pitch 基准。 */
		FRotator3d PanningRotation = FRotator3d::ZeroRotator;
	};

	UE_DEFINE_CAMERA_NODE_EVALUATOR(FADLockOnFramingCameraNodeEvaluator)
}

void UADLockOnFramingCameraNode::OnBuild(FCameraObjectBuildContext& BuildContext)
{
	if (TargetLocation.Variable != nullptr)
	{
		// Global Modifier 的输入来自共享 Evaluation Data，不能将该变量保留为 Rig 私有数据。
		FCameraVariableDefinition VariableDefinition = TargetLocation.Variable->GetVariableDefinition();
		VariableDefinition.bIsPrivate = false;
		BuildContext.AllocationInfo.VariableTableInfo.VariableDefinitions.Add(VariableDefinition);
	}
}

FCameraNodeEvaluatorPtr UADLockOnFramingCameraNode::OnBuildEvaluator(
	FCameraNodeEvaluatorBuilder& Builder) const
{
	return Builder.BuildEvaluator<UE::Cameras::FADLockOnFramingCameraNodeEvaluator>();
}
