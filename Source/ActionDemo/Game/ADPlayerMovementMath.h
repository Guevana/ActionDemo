#pragma once

#include "CoreMinimal.h"
#include "Math/RotationMatrix.h"

/** 与 Controller/UObject 解耦的玩家移动纯计算，供锁敌输入和自动化测试共用。 */
struct FADPlayerMovementMath
{
	/** 锁定移动与面向目标只服务普通步行；疾跑时回到自由移动和输入朝向。 */
	static bool ShouldUseLockOnWalkControl(bool bIsLockOnMode, bool bIsSprinting)
	{
		return bIsLockOnMode && !bIsSprinting;
	}

	/** 锁敌只在无 Montage 的普通 Locomotion 阶段接管角色朝向。 */
	static bool ShouldFaceLockOnTarget(bool bIsLockOnMode, bool bIsSprinting, bool bIsAnyMontagePlaying)
	{
		return bIsLockOnMode && !bIsSprinting && !bIsAnyMontagePlaying;
	}

	/** 将二维输入转换到实际输出镜头的水平坐标系，并保留模拟量幅度。 */
	static FVector BuildCameraRelativeWorldInput(const FVector2D& MovementInput, double CameraYawDegrees)
	{
		const FVector2D ClampedInput = MovementInput.GetClampedToMaxSize(1.0);
		const FRotator CameraYawRotation(0.0, CameraYawDegrees, 0.0);
		const FVector CameraForward = FRotationMatrix(CameraYawRotation).GetUnitAxis(EAxis::X);
		const FVector CameraRight = FRotationMatrix(CameraYawRotation).GetUnitAxis(EAxis::Y);
		return (CameraForward * ClampedInput.Y + CameraRight * ClampedInput.X).GetClampedToMaxSize(1.0);
	}

	/**
	 * 贴身时仅移除朝目标的输入分量；横移和远离目标的分量保持不变。
	 * 这使最小距离规则不再依赖“W 就是朝目标”的旧锁敌坐标系假设。
	 */
	static FVector ConstrainCloseRangeMove(
		const FVector& WorldInput,
		const FVector& PlayerLocation,
		const FVector& TargetLocation,
		double MinTargetDistance,
		bool bAllowMoveTowardTarget)
	{
		FVector HorizontalInput(WorldInput.X, WorldInput.Y, 0.0);
		HorizontalInput = HorizontalInput.GetClampedToMaxSize(1.0);
		if (bAllowMoveTowardTarget || MinTargetDistance <= 0.0 || HorizontalInput.IsNearlyZero())
		{
			return HorizontalInput;
		}

		FVector ToTarget = TargetLocation - PlayerLocation;
		ToTarget.Z = 0.0;
		const double TargetDistance = ToTarget.Size();
		if (TargetDistance > MinTargetDistance || TargetDistance <= UE_DOUBLE_SMALL_NUMBER)
		{
			return HorizontalInput;
		}

		const FVector TargetDirection = ToTarget / TargetDistance;
		const double TowardTargetAmount = FVector::DotProduct(HorizontalInput, TargetDirection);
		if (TowardTargetAmount > 0.0)
		{
			HorizontalInput -= TargetDirection * TowardTargetAmount;
		}

		return HorizontalInput.GetClampedToMaxSize(1.0);
	}
};
