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
		Result.Roll = 0.0;
		return Result;
	}
};
