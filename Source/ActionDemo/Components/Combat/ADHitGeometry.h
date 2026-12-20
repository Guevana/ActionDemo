#pragma once
#include "CoreMinimal.h"
#include "CollisionShape.h"
#include "Components/Combat/ADHitDetectionProfile.h"

class UCapsuleComponent;

/** 真实检测与预测共同使用的形状解析；调用方只提供对应时刻的锚点。 */
struct ACTIONDEMO_API FADResolvedHitShape
{
	FTransform Transform = FTransform::Identity;
	// 由锚点指向判定中心，沿形状局部轴表达并已计入缩放。刀刃随手腕旋转时中心走弧线。
	FVector CenterOffset = FVector::ZeroVector;
	FVector GetAnchorLocation() const { return Transform.GetLocation() - Transform.GetRotation().RotateVector(CenterOffset); }

	FVector HalfExtent = FVector::ZeroVector;
	float SphereRadius = 0, CapsuleRadius = 0, CapsuleHalfHeight = 0;
};

struct ACTIONDEMO_API FADHitGeometry
{
	static bool Resolve(const FADHitVolumeDefinition& Definition, const FTransform& Owner,
		const FTransform& Snapshot, TFunctionRef<bool(FName, FTransform&)> GetAnchor, FADResolvedHitShape& OutShape);
	/** 直线平移由 Sweep 覆盖。子步限制转动、尺寸变化以及偏心形状的弧线误差。 */
	static int32 CalculateSamplingSubsteps(const FADHitVolumeDefinition& Definition,
		const FADResolvedHitShape& Start, const FADResolvedHitShape& End,
		const UADHitDetectionProfile& Profile, int32& OutRequired);
	static FADResolvedHitShape Interpolate(const FADResolvedHitShape& Start, const FADResolvedHitShape& End, float Alpha);
	static FCollisionShape MakeShape(const FADHitVolumeDefinition& Definition, const FADResolvedHitShape& Shape);
	/** 取起始重叠时最贴近目标的攻击体参考点。胶囊取轴线，盒体取有向盒内的最近点。 */
	static FVector OverlapProbe(EADHitVolumeShape Type, const FADResolvedHitShape& Shape,
		const FVector& SweepStart, const FVector& TargetCenter);
	/** 仅用于表现。目标胶囊的中轴、端盖和缩放均按世界空间处理，原始 HitResult 保持不变。 */
	static void ResolveCapsuleContact(const UCapsuleComponent& Capsule, const FVector& Probe,
		const FVector& Attacker, FVector& OutPoint, FVector& OutNormal);

	static float Reach(const FADHitVolumeDefinition& Definition, const FADResolvedHitShape& Shape);
};
