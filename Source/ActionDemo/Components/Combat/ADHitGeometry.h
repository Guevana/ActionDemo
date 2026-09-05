#pragma once
#include "CoreMinimal.h"
#include "CollisionShape.h"
#include "Components/Combat/ADHitDetectionProfile.h"

/** 真实检测与预测共同使用的形状解析；调用方只提供对应时刻的锚点。 */
struct ACTIONDEMO_API FADResolvedHitShape
{
	FTransform Transform = FTransform::Identity;
	FVector HalfExtent = FVector::ZeroVector;
	float SphereRadius = 0, CapsuleRadius = 0, CapsuleHalfHeight = 0;
};

struct ACTIONDEMO_API FADHitGeometry
{
	static bool Resolve(const FADHitVolumeDefinition& Definition, const FTransform& Owner,
		const FTransform& Snapshot, TFunctionRef<bool(FName, FTransform&)> GetAnchor, FADResolvedHitShape& OutShape);
	static FCollisionShape MakeShape(const FADHitVolumeDefinition& Definition, const FADResolvedHitShape& Shape);
	static float Reach(const FADHitVolumeDefinition& Definition, const FADResolvedHitShape& Shape);
};
