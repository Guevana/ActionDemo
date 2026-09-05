#include "Components/Combat/ADHitGeometry.h"
#include "Math/RotationMatrix.h"
namespace { constexpr float MinHitShapeSize = 0.1f; }
bool FADHitGeometry::Resolve(const FADHitVolumeDefinition& Definition, const FTransform& Owner, const FTransform& Snapshot, TFunctionRef<bool(FName, FTransform&)> GetAnchor, FADResolvedHitShape& OutShape)
{
	FTransform AnchorTransform = FTransform::Identity;

	switch (Definition.AnchorMode)
	{
	case EADHitAnchorMode::MeshBoneOrSocketFollow:
		if (!GetAnchor(Definition.AnchorName, AnchorTransform))
		{
			return false;
		}
		break;
	case EADHitAnchorMode::OwnerRootFollow:
		AnchorTransform = Owner;
		break;
	case EADHitAnchorMode::OwnerWorldSnapshot:
	case EADHitAnchorMode::LockedTargetWorldSnapshot:
		AnchorTransform = Snapshot;
		break;
	case EADHitAnchorMode::MeshSegmentFollow:
		{
			FTransform StartTransform;
			FTransform EndTransform;
			if (!GetAnchor(Definition.AnchorName, StartTransform)
				|| !GetAnchor(Definition.SecondaryAnchorName, EndTransform))
			{
				return false;
			}

			const FVector AxisVector = EndTransform.GetLocation() - StartTransform.GetLocation();
			const float AxisLength = AxisVector.Size();
			if (AxisLength < MinHitShapeSize)
			{
				return false;
			}

			const FVector AxisX = AxisVector / AxisLength;
			FVector AxisZ = StartTransform.GetUnitAxis(EAxis::Z);
			AxisZ = (AxisZ - AxisX * FVector::DotProduct(AxisZ, AxisX)).GetSafeNormal();
			if (AxisZ.IsNearlyZero())
			{
				const FVector OwnerUp = Owner.GetUnitAxis(EAxis::Z);
				AxisZ = (OwnerUp - AxisX * FVector::DotProduct(OwnerUp, AxisX)).GetSafeNormal();
			}
			if (AxisZ.IsNearlyZero())
			{
				AxisZ = FVector::UpVector;
			}

			AnchorTransform = FTransform(
				FRotationMatrix::MakeFromXZ(AxisX, AxisZ).ToQuat(),
				(StartTransform.GetLocation() + EndTransform.GetLocation()) * 0.5f);
			OutShape.HalfExtent.X = AxisLength * 0.5f + FMath::Max(0.0f, Definition.SegmentAxisPadding);
		}
		break;
	default:
		return false;
	}

	OutShape.Transform = Definition.LocalTransform * AnchorTransform;
	OutShape.SphereRadius = FMath::Max(MinHitShapeSize, Definition.SphereRadius);
	OutShape.CapsuleRadius = FMath::Max(MinHitShapeSize, Definition.CapsuleRadius);
	OutShape.CapsuleHalfHeight = FMath::Max(OutShape.CapsuleRadius, Definition.CapsuleHalfHeight);
	const FVector SafeBoxExtent(
		FMath::Max(MinHitShapeSize, Definition.BoxHalfExtent.X),
		FMath::Max(MinHitShapeSize, Definition.BoxHalfExtent.Y),
		FMath::Max(MinHitShapeSize, Definition.BoxHalfExtent.Z));
	if (Definition.AnchorMode == EADHitAnchorMode::MeshSegmentFollow)
	{
		OutShape.HalfExtent.Y = SafeBoxExtent.Y;
		OutShape.HalfExtent.Z = SafeBoxExtent.Z;
	}
	else
	{
		OutShape.HalfExtent = SafeBoxExtent;
	}
	return true;
}
FCollisionShape FADHitGeometry::MakeShape(
	const FADHitVolumeDefinition& Definition,
	const FADResolvedHitShape& Shape)
{
	switch (Definition.Shape)
	{
	case EADHitVolumeShape::Sphere:
		return FCollisionShape::MakeSphere(Shape.SphereRadius);
	case EADHitVolumeShape::Capsule:
		return FCollisionShape::MakeCapsule(Shape.CapsuleRadius, Shape.CapsuleHalfHeight);
	case EADHitVolumeShape::Box:
	default:
		return FCollisionShape::MakeBox(Shape.HalfExtent);
	}
}

float FADHitGeometry::Reach(
	const FADHitVolumeDefinition& Definition,
	const FADResolvedHitShape& Shape)
{
	switch (Definition.Shape)
	{
	case EADHitVolumeShape::Sphere:
		return Shape.SphereRadius;
	case EADHitVolumeShape::Capsule:
		return Shape.CapsuleHalfHeight;
	case EADHitVolumeShape::Box:
	default:
		return Shape.HalfExtent.Size();
	}
}
