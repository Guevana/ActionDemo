#include "Components/Combat/ADHitGeometry.h"
#include "Math/RotationMatrix.h"
#include "Components/CapsuleComponent.h"

bool FADHitGeometry::Resolve(const FADHitVolumeDefinition& Definition, const FTransform& Owner, const FTransform& Snapshot, TFunctionRef<bool(FName, FTransform&)> GetAnchor, FADResolvedHitShape& OutShape)
{
	constexpr float MinHitShapeSize = 0.1f;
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
	OutShape.CenterOffset = OutShape.Transform.GetRotation().UnrotateVector(
		OutShape.Transform.GetLocation() - AnchorTransform.GetLocation());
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
int32 FADHitGeometry::CalculateSamplingSubsteps(const FADHitVolumeDefinition& Definition,
	const FADResolvedHitShape& Start, const FADResolvedHitShape& End,
	const UADHitDetectionProfile& Profile, int32& OutRequired)
{
	// Sweep 对形状的中心连线做连续检测。角度乘最远点半径是旋转造成的位移上界，
	// 再加上同一局部点因尺寸插值产生的位移，保证单步形状误差受 MaxPathError 限制。
	double SizeChange;
	const double Angle = Start.Transform.GetRotation().AngularDistance(End.Transform.GetRotation());
	switch (Definition.Shape)
	{
	case EADHitVolumeShape::Sphere:
		SizeChange = FMath::Abs(End.SphereRadius - Start.SphereRadius);
		break;
	case EADHitVolumeShape::Capsule:
		SizeChange = FMath::Abs(End.CapsuleRadius - Start.CapsuleRadius)
			+ FMath::Abs((End.CapsuleHalfHeight - End.CapsuleRadius) - (Start.CapsuleHalfHeight - Start.CapsuleRadius));
		break;
	default:
		SizeChange = FVector::Distance(Start.HalfExtent, End.HalfExtent);
		break;
	}
	const double RotationError = Definition.Shape == EADHitVolumeShape::Sphere
		? 0. : Angle * FMath::Max(Reach(Definition, Start), Reach(Definition, End));
	const double ShapeError = SizeChange + RotationError;
	const double Tolerance = FMath::Max(1.f, Profile.MaxPathError);
	double Needed = ShapeError / Tolerance;
	if (Angle > 0. && (!Start.CenterOffset.IsZero() || !End.CenterOffset.IsZero()))
	{
		// 中心沿旋转锚点运动。弦与弧的最大距离不超过二阶导数上界 / (8 * n²)，
		// 偏心量在两帧间线性变化。求满足 ShapeError/n + ArcError/n² <= Tolerance 的最小步数。
		const double Radius = FMath::Max(Start.CenterOffset.Size(), End.CenterOffset.Size());
		const double OffsetChange = FVector::Distance(Start.CenterOffset, End.CenterOffset);
		const double ArcError = (Angle * Angle * Radius + 2. * Angle * OffsetChange) / 8.;
		Needed = (ShapeError + FMath::Sqrt(ShapeError * ShapeError + 4. * Tolerance * ArcError)) / (2. * Tolerance);
	}
	OutRequired = FMath::IsFinite(Needed) && Needed < MAX_int32 ? FMath::Max(1, FMath::CeilToInt(Needed)) : MAX_int32;
	return FMath::Min(OutRequired, FMath::Clamp(Profile.MaxSubstepsPerFrame, 1, UADHitDetectionProfile::HardMaxSubsteps));
}

FADResolvedHitShape FADHitGeometry::Interpolate(
	const FADResolvedHitShape& Start, const FADResolvedHitShape& End, float Alpha)
{
	if (Alpha <= 0.f) return Start;
	if (Alpha >= 1.f) return End;
	FADResolvedHitShape Result;
	const FQuat Rotation = FQuat::Slerp(Start.Transform.GetRotation(), End.Transform.GetRotation(), Alpha).GetNormalized();
	Result.CenterOffset = FMath::Lerp(Start.CenterOffset, End.CenterOffset, Alpha);
	Result.Transform.SetRotation(Rotation);
	Result.Transform.SetLocation(FMath::Lerp(Start.GetAnchorLocation(), End.GetAnchorLocation(), Alpha)
		+ Rotation.RotateVector(Result.CenterOffset));
	Result.HalfExtent = FMath::Lerp(Start.HalfExtent, End.HalfExtent, Alpha);
	Result.SphereRadius = FMath::Lerp(Start.SphereRadius, End.SphereRadius, Alpha);
	Result.CapsuleRadius = FMath::Lerp(Start.CapsuleRadius, End.CapsuleRadius, Alpha);
	Result.CapsuleHalfHeight = FMath::Lerp(Start.CapsuleHalfHeight, End.CapsuleHalfHeight, Alpha);
	return Result;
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

FVector FADHitGeometry::OverlapProbe(EADHitVolumeShape Type, const FADResolvedHitShape& Shape,
	const FVector& SweepStart, const FVector& TargetCenter)
{
	// Sweep 使用子步末端的旋转和平移起点；查询尺寸已经是世界单位，不再应用骨骼缩放。
	const FQuat Rotation = Shape.Transform.GetRotation();
	const FVector Local = Rotation.UnrotateVector(TargetCenter - SweepStart);
	if (Type == EADHitVolumeShape::Box)
	{
		const FVector Nearest = Local.BoundToBox(-Shape.HalfExtent, Shape.HalfExtent);
		return Nearest.Equals(Local) ? SweepStart : SweepStart + Rotation.RotateVector(Nearest);
	}
	if (Type == EADHitVolumeShape::Capsule)
	{
		const double Axis = FMath::Max(0.f, Shape.CapsuleHalfHeight - Shape.CapsuleRadius);
		return SweepStart + Rotation.GetAxisZ() * FMath::Clamp(Local.Z, -Axis, Axis);
	}
	return SweepStart;
}

void FADHitGeometry::ResolveCapsuleContact(const UCapsuleComponent& Capsule, const FVector& Probe,
	const FVector& Attacker, FVector& OutPoint, FVector& OutNormal)
{
	const FVector Center = Capsule.GetComponentLocation();
	const FVector Axis = Capsule.GetUpVector();
	const double HalfSegment = Capsule.GetScaledCapsuleHalfHeight_WithoutHemisphere();
	const FVector Delta = Probe - Center;
	const FVector OnAxis = Center + Axis * FMath::Clamp(Delta.Dot(Axis), -HalfSegment, HalfSegment);
	OutNormal = (Probe - OnAxis).GetSafeNormal();
	if (OutNormal.IsNearlyZero())
	{
		// 形状中心落在中轴上时，取朝向攻击者的径向；共轴时用胶囊局部前向消除抖动。
		OutNormal = FVector::VectorPlaneProject(Attacker - Center, Axis).GetSafeNormal();
		if (OutNormal.IsNearlyZero())
		{
			OutNormal = Capsule.GetForwardVector();
		}
	}
	OutPoint = OnAxis + OutNormal * Capsule.GetScaledCapsuleRadius();
}
