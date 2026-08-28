#pragma once

#include "CoreMinimal.h"

/** 锁敌构图安全区。坐标与 Gameplay Cameras 的屏幕归一化坐标一致，左上为 (0, 0)。 */
struct FADLockOnScreenSafeZone
{
	double Left = 0.30;
	double Top = 0.32;
	double Right = 0.70;
	double Bottom = 0.68;

	FADLockOnScreenSafeZone GetSanitized() const
	{
		FADLockOnScreenSafeZone Result;
		Result.Left = FMath::Clamp(FMath::Min(Left, Right), 0.0, 1.0);
		Result.Right = FMath::Clamp(FMath::Max(Left, Right), 0.0, 1.0);
		Result.Top = FMath::Clamp(FMath::Min(Top, Bottom), 0.0, 1.0);
		Result.Bottom = FMath::Clamp(FMath::Max(Top, Bottom), 0.0, 1.0);
		return Result;
	}
};

/** 与 UObject 解耦的锁敌构图纯计算，便于验证边界与 Pitch 限幅。 */
struct FADLockOnFramingMath
{
	/** 贴身时复用旧方向；没有旧方向时才使用玩家 Forward 等调用方回退方向。 */
	static FVector2d ResolveStableRearReferenceDirection(
		const FVector2d& PlayerToTarget,
		double StableReferenceMinDistance,
		const FVector2d& LastStableDirection,
		bool bHasLastStableDirection,
		const FVector2d& FallbackDirection,
		bool& bOutAcceptedCurrentDirection)
	{
		bOutAcceptedCurrentDirection =
			PlayerToTarget.SizeSquared() >= FMath::Square(FMath::Max(0.0, StableReferenceMinDistance));
		if (bOutAcceptedCurrentDirection)
		{
			return PlayerToTarget.GetSafeNormal();
		}
		if (bHasLastStableDirection && !LastStableDirection.IsNearlyZero())
		{
			return LastStableDirection.GetSafeNormal();
		}
		if (!FallbackDirection.IsNearlyZero())
		{
			return FallbackDirection.GetSafeNormal();
		}
		return FVector2d(1.0, 0.0);
	}

	/** 返回从当前水平朝向转到目标水平朝向的锁敌后方修正量（度）。 */
	static double CalculateRearYawCorrection(
		double CurrentYawDegrees,
		double DesiredRearYawDegrees,
		double DeltaTime,
		double RearFollowStartAngle,
		double MaxRearDeviationAngle,
		double RearFollowYawSpeed,
		double PreferredTurnSign = 1.0)
	{
		const double SafeMaxAngle = FMath::Clamp(FMath::Abs(MaxRearDeviationAngle), 0.0, 89.0);
		const double SafeStartAngle = FMath::Clamp(
			FMath::Abs(RearFollowStartAngle),
			0.0,
			SafeMaxAngle);
		double SignedError = FMath::FindDeltaAngleDegrees(CurrentYawDegrees, DesiredRearYawDegrees);
		const double ErrorMagnitude = FMath::Abs(SignedError);
		if (ErrorMagnitude <= SafeStartAngle)
		{
			return 0.0;
		}

		// 正好 180 度时两条路径等长，必须沿用历史方向，避免逐帧左右翻转。
		if (FMath::IsNearlyEqual(ErrorMagnitude, 180.0, UE_DOUBLE_SMALL_NUMBER))
		{
			SignedError = PreferredTurnSign < 0.0 ? -ErrorMagnitude : ErrorMagnitude;
		}

		const double FollowStep = FMath::Max(0.0, RearFollowYawSpeed) * FMath::Max(0.0, DeltaTime);
		double CorrectionMagnitude = FMath::Min(ErrorMagnitude - SafeStartAngle, FollowStep);
		const double RemainingError = ErrorMagnitude - CorrectionMagnitude;
		if (RemainingError > SafeMaxAngle)
		{
			// 渐进跟随追不上时当帧钳回硬边界，绝不让镜头进入角色前方。
			CorrectionMagnitude += RemainingError - SafeMaxAngle;
		}

		return SignedError < 0.0 ? -CorrectionMagnitude : CorrectionMagnitude;
	}

	static double DirectionToYawDegrees(const FVector2d& Direction)
	{
		return FMath::RadiansToDegrees(FMath::Atan2(Direction.Y, Direction.X));
	}

	static FVector2d ClampToSafeZone(const FVector2d& ScreenPosition, const FADLockOnScreenSafeZone& InZone)
	{
		const FADLockOnScreenSafeZone Zone = InZone.GetSanitized();
		return FVector2d(
			FMath::Clamp(ScreenPosition.X, Zone.Left, Zone.Right),
			FMath::Clamp(ScreenPosition.Y, Zone.Top, Zone.Bottom));
	}

	static bool IsInsideSafeZone(const FVector2d& ScreenPosition, const FADLockOnScreenSafeZone& Zone)
	{
		return ClampToSafeZone(ScreenPosition, Zone).Equals(ScreenPosition, UE_DOUBLE_SMALL_NUMBER);
	}

	/** Pitch 达限时只截断竖直分量，Yaw 仍按本帧构图修正。 */
	static FRotator3d AccumulateWithPitchLimit(
		const FRotator3d& CurrentOffset,
		const FRotator3d& Correction,
		double MaxPitchOffset)
	{
		FRotator3d Result = CurrentOffset + Correction;
		Result.Pitch = FMath::Clamp(Result.Pitch, -FMath::Abs(MaxPitchOffset), FMath::Abs(MaxPitchOffset));
		Result.Yaw = FMath::UnwindDegrees(Result.Yaw);
		Result.Roll = 0.0;
		return Result;
	}
};
