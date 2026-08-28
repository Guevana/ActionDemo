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

			const APawn* PlayerPawn = ResolvePlayerPawn(Params);
			const FVector3d PlayerPivot = PlayerPawn != nullptr
				? FVector3d(PlayerPawn->GetActorLocation())
				: OutResult.CameraPose.GetTarget();

			// 先读取当前构图，为 180 度等距换侧提供稳定方向；投影失败仍会先执行世界空间后方约束。
			FCameraPose LastShotPose = OutResult.CameraPose;
			ApplyPanningAroundPlayer(LastShotPose, PlayerPivot);
			const TOptional<FVector2d> InitialScreenPosition = ProjectTarget(LastShotPose, Params, TargetLocation);
			const double PreferredTurnSign = ResolvePreferredTurnSign(InitialScreenPosition);

			ApplyRearConstraint(
				Params.DeltaTime,
				*Node,
				PlayerPawn,
				PlayerPivot,
				TargetLocation,
				OutResult.CameraPose,
				PreferredTurnSign);

			LastShotPose = OutResult.CameraPose;
			ApplyPanningAroundPlayer(LastShotPose, PlayerPivot);

			const TOptional<FVector2d> ProjectedScreenPosition = ProjectTarget(LastShotPose, Params, TargetLocation);
			if (!ProjectedScreenPosition.IsSet())
			{
				// 即使基础 Rig 暂时把目标放到投影面后方，世界空间后方约束仍必须输出。
				ApplyPanningAroundPlayer(OutResult.CameraPose, PlayerPivot);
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

			// 屏幕安全区的水平修正也不能把镜头推出玩家后方硬边界。
			ApplyRearConstraint(
				0.0,
				*Node,
				PlayerPawn,
				PlayerPivot,
				TargetLocation,
				OutResult.CameraPose,
				PreferredTurnSign);
			ApplyPanningAroundPlayer(OutResult.CameraPose, PlayerPivot);
		}

	private:
		const APawn* ResolvePlayerPawn(const FCameraNodeEvaluationParams& Params) const
		{
			if (Params.EvaluationContext.IsValid())
			{
				if (const APlayerController* PlayerController = Params.EvaluationContext->GetPlayerController())
				{
					if (const APawn* PlayerPawn = PlayerController->GetPawn())
					{
						return PlayerPawn;
					}
				}
			}

			return nullptr;
		}

		TOptional<FVector2d> ProjectTarget(
			const FCameraPose& CameraPose,
			const FCameraNodeEvaluationParams& Params,
			const FVector3d& TargetLocation) const
		{
			const FMatrix ViewProjectionMatrix = FCameraPoseMath::BuildViewProjectionMatrix(CameraPose, Params.EvaluationContext);
			return FCameraPoseMath::ProjectToScreen(ViewProjectionMatrix, TargetLocation, true);
		}

		double ResolvePreferredTurnSign(const TOptional<FVector2d>& ScreenPosition) const
		{
			if (!FMath::IsNearlyZero(LastRearTurnSign))
			{
				return LastRearTurnSign;
			}
			if (ScreenPosition.IsSet() && !FMath::IsNearlyEqual(ScreenPosition->X, 0.5, UE_DOUBLE_SMALL_NUMBER))
			{
				return ScreenPosition->X < 0.5 ? -1.0 : 1.0;
			}
			return 1.0;
		}

		FVector2d ResolvePlayerToTargetDirection(
			const UADLockOnFramingCameraNode& Node,
			const APawn* PlayerPawn,
			const FVector3d& PlayerPivot,
			const FVector3d& TargetLocation)
		{
			const FVector2d ToTarget(TargetLocation.X - PlayerPivot.X, TargetLocation.Y - PlayerPivot.Y);
			FVector2d FallbackDirection(1.0, 0.0);
			if (PlayerPawn != nullptr)
			{
				const FVector Forward = PlayerPawn->GetActorForwardVector();
				FallbackDirection = FVector2d(Forward.X, Forward.Y);
			}

			bool bAcceptedCurrentDirection = false;
			const FVector2d ResolvedDirection = FADLockOnFramingMath::ResolveStableRearReferenceDirection(
				ToTarget,
				Node.StableRearReferenceMinDistance,
				LastStablePlayerToTargetDirection,
				bHasStablePlayerToTargetDirection,
				FallbackDirection,
				bAcceptedCurrentDirection);
			if (bAcceptedCurrentDirection)
			{
				LastStablePlayerToTargetDirection = ResolvedDirection;
				bHasStablePlayerToTargetDirection = true;
			}
			return ResolvedDirection;
		}

		void ApplyRearConstraint(
			double DeltaTime,
			const UADLockOnFramingCameraNode& Node,
			const APawn* PlayerPawn,
			const FVector3d& PlayerPivot,
			const FVector3d& TargetLocation,
			const FCameraPose& BaseCameraPose,
			double PreferredTurnSign)
		{
			FCameraPose CurrentPose = BaseCameraPose;
			ApplyPanningAroundPlayer(CurrentPose, PlayerPivot);
			const FVector3d CameraOffset3d = CurrentPose.GetLocation() - PlayerPivot;
			const FVector2d CameraOffset(CameraOffset3d.X, CameraOffset3d.Y);
			if (CameraOffset.IsNearlyZero())
			{
				return;
			}

			const FVector2d PlayerToTarget = ResolvePlayerToTargetDirection(Node, PlayerPawn, PlayerPivot, TargetLocation);
			const double CurrentCameraYaw = FADLockOnFramingMath::DirectionToYawDegrees(CameraOffset);
			const double DesiredRearYaw = FADLockOnFramingMath::DirectionToYawDegrees(-PlayerToTarget);
			const double RearYawCorrection = FADLockOnFramingMath::CalculateRearYawCorrection(
				CurrentCameraYaw,
				DesiredRearYaw,
				DeltaTime,
				Node.RearFollowStartAngle,
				Node.MaxRearDeviationAngle,
				Node.RearFollowYawSpeed,
				PreferredTurnSign);
			if (FMath::IsNearlyZero(RearYawCorrection))
			{
				return;
			}

			LastRearTurnSign = RearYawCorrection < 0.0 ? -1.0 : 1.0;
			PanningRotation = FADLockOnFramingMath::AccumulateWithPitchLimit(
				PanningRotation,
				FRotator3d(0.0, RearYawCorrection, 0.0),
				Node.MaxPitchOffset);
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
		FVector2d LastStablePlayerToTargetDirection = FVector2d::Zero();
		double LastRearTurnSign = 0.0;
		bool bHasStablePlayerToTargetDirection = false;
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
