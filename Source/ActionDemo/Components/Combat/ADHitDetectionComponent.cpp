#include "Components/Combat/ADHitDetectionComponent.h"
#include "Core/ADLog.h"

#include "Animation/AnimSequenceBase.h"
#include "Character/Base/ADCharacterBase.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Components/Combat/ADCombatProjectile.h"
#include "Components/SkeletalMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

namespace
{
	constexpr float MinHitShapeSize = 0.1f;
	constexpr int32 HardMaxSubsteps = 16;

	TAutoConsoleVariable<int32> CVarADHitDetectionDebug(
		TEXT("ad.HitDetection.Debug"),
		0,
		TEXT("0=off, 1=current hit volumes, 2=full sampled path and confirmed hits"),
		ECVF_Cheat);

	FTransform InterpolateTransform(const FTransform& Start, const FTransform& End, const float Alpha)
	{
		FTransform Result;
		Result.SetLocation(FMath::Lerp(Start.GetLocation(), End.GetLocation(), Alpha));
		Result.SetRotation(FQuat::Slerp(Start.GetRotation(), End.GetRotation(), Alpha).GetNormalized());
		Result.SetScale3D(FMath::Lerp(Start.GetScale3D(), End.GetScale3D(), Alpha));
		return Result;
	}
}

UADHitDetectionComponent::UADHitDetectionComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UADHitDetectionComponent::BeginHitWindow(
	const int32 NotifyInstanceID,
	UAnimSequenceBase* SourceAnimation,
	UADHitDetectionProfile* Profile,
	USkeletalMeshComponent* SourceMeshComp)
{
	if (NotifyInstanceID == INDEX_NONE || Profile == nullptr || SourceMeshComp == nullptr)
	{
		UE_LOG(LogActionDemo, Warning, TEXT("[ActionDemo] Hit window skipped: invalid notify id, profile, or source mesh."));
		return;
	}

	AADCharacterBase* OwnerCharacter = GetOwnerCharacter();
	UADCombatComponent* CombatComponent = OwnerCharacter != nullptr ? OwnerCharacter->GetCombatComponent() : nullptr;
	if (OwnerCharacter == nullptr || OwnerCharacter->IsDead() || CombatComponent == nullptr)
	{
		return;
	}

	FADHitSourceContext SourceContext;
	if (!CombatComponent->CaptureHitSourceContext(Profile->HitEventTag, SourceContext))
	{
		UE_LOG(
			LogActionDemo,
			Warning,
			TEXT("[ActionDemo] Hit window skipped: no active attack context. Profile=%s NotifyID=%d"),
			*GetNameSafe(Profile),
			NotifyInstanceID);
		return;
	}
	SourceContext.TargetReaction = Profile->TargetReaction;
	// 命中强度与音频 Profile 一样在窗口开始时冻结，迟到的投射物命中只会消费快照。
	SourceContext.ImpactStrength = Profile->ImpactStrength;

	EndHitWindowInternal(NotifyInstanceID);
	FActiveHitWindow& Window = ActiveWindows.Add(NotifyInstanceID);
	Window.SourceAnimation = SourceAnimation;
	Window.Profile = Profile;
	Window.SourceMeshComponent = SourceMeshComp;
	Window.SourceContext = SourceContext;

	UE_LOG(
		LogActionDemo,
		Log,
		TEXT("[ActionDemo] Hit window begin. Profile=%s NotifyID=%d Action=%s Serial=%d"),
		*GetNameSafe(Profile),
		NotifyInstanceID,
		*SourceContext.SourceActionTag.ToString(),
		SourceContext.SourceActionSerial);

	if (Profile->Mode == EADHitDetectionMode::WindowBoundProjectile)
	{
		SpawnWindowProjectile(NotifyInstanceID);
		return;
	}

	Window.VolumeStates.SetNum(Profile->Volumes.Num());
	for (int32 VolumeIndex = 0; VolumeIndex < Profile->Volumes.Num(); ++VolumeIndex)
	{
		InitializeVolumeState(Window, VolumeIndex);
	}
	for (int32 VolumeIndex = 0; VolumeIndex < Profile->Volumes.Num(); ++VolumeIndex)
	{
		EvaluateVolume(NotifyInstanceID, VolumeIndex);
	}
}

void UADHitDetectionComponent::UpdateHitWindow(
	const int32 NotifyInstanceID,
	UAnimSequenceBase* SourceAnimation,
	const float DeltaTime)
{
	FActiveHitWindow* Window = ActiveWindows.Find(NotifyInstanceID);
	if (Window == nullptr || Window->SourceAnimation.Get() != SourceAnimation)
	{
		return;
	}

	if (!IsWindowContextCurrent(*Window))
	{
		EndHitWindowInternal(NotifyInstanceID);
		return;
	}

	UADHitDetectionProfile* Profile = Window->Profile.Get();
	if (Profile == nullptr || Profile->Mode != EADHitDetectionMode::VolumeSet)
	{
		return;
	}

	for (int32 VolumeIndex = 0; VolumeIndex < Profile->Volumes.Num(); ++VolumeIndex)
	{
		EvaluateVolume(NotifyInstanceID, VolumeIndex);
	}
}

void UADHitDetectionComponent::EndHitWindow(const int32 NotifyInstanceID, UAnimSequenceBase* SourceAnimation)
{
	const FActiveHitWindow* Window = ActiveWindows.Find(NotifyInstanceID);
	if (Window == nullptr || Window->SourceAnimation.Get() != SourceAnimation)
	{
		return;
	}
	EndHitWindowInternal(NotifyInstanceID);
}

void UADHitDetectionComponent::ResetHitWindows()
{
	TArray<int32> NotifyInstanceIDs;
	ActiveWindows.GetKeys(NotifyInstanceIDs);
	for (const int32 NotifyInstanceID : NotifyInstanceIDs)
	{
		EndHitWindowInternal(NotifyInstanceID);
	}
}

bool UADHitDetectionComponent::SubmitProjectileHit(
	const int32 NotifyInstanceID,
	AActor* HitActor,
	const FHitResult& HitResult)
{
	FActiveHitWindow* Window = ActiveWindows.Find(NotifyInstanceID);
	if (Window == nullptr || Window->Profile.Get() == nullptr
		|| Window->Profile->Mode != EADHitDetectionMode::WindowBoundProjectile)
	{
		return false;
	}
	if (!IsWindowContextCurrent(*Window))
	{
		EndHitWindowInternal(NotifyInstanceID);
		return false;
	}

	return ProcessHitResult(NotifyInstanceID, HitActor, HitResult);
}

int32 UADHitDetectionComponent::CalculateSamplingSubsteps(
	const float TranslationDistance,
	const float AngularDistanceRadians,
	const float ShapeReach,
	const float MaxPathError,
	const int32 MaxSubsteps,
	bool& bOutClamped)
{
	const float ApproximatePathLength = FMath::Max(0.0f, TranslationDistance)
		+ FMath::Max(0.0f, AngularDistanceRadians) * FMath::Max(0.0f, ShapeReach);
	const int32 RequiredSubsteps = FMath::Max(1, FMath::CeilToInt(ApproximatePathLength / FMath::Max(1.0f, MaxPathError)));
	const int32 SafeMaxSubsteps = FMath::Clamp(MaxSubsteps, 1, HardMaxSubsteps);
	bOutClamped = RequiredSubsteps > SafeMaxSubsteps;
	return FMath::Min(RequiredSubsteps, SafeMaxSubsteps);
}

void UADHitDetectionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ResetHitWindows();
	Super::EndPlay(EndPlayReason);
}

AADCharacterBase* UADHitDetectionComponent::GetOwnerCharacter() const
{
	return Cast<AADCharacterBase>(GetOwner());
}

bool UADHitDetectionComponent::IsWindowContextCurrent(const FActiveHitWindow& Window) const
{
	const AADCharacterBase* OwnerCharacter = GetOwnerCharacter();
	const UADCombatComponent* CombatComponent = OwnerCharacter != nullptr ? OwnerCharacter->GetCombatComponent() : nullptr;
	return OwnerCharacter != nullptr && !OwnerCharacter->IsDead() && CombatComponent != nullptr
		&& CombatComponent->IsCurrentActionContext(
			Window.SourceContext.SourceActionTag,
			Window.SourceContext.SourceActionSerial);
}

bool UADHitDetectionComponent::InitializeVolumeState(FActiveHitWindow& Window, const int32 VolumeIndex)
{
	UADHitDetectionProfile* Profile = Window.Profile.Get();
	if (Profile == nullptr || !Profile->Volumes.IsValidIndex(VolumeIndex) || !Window.VolumeStates.IsValidIndex(VolumeIndex))
	{
		return false;
	}

	FActiveVolumeState& State = Window.VolumeStates[VolumeIndex];
	const FADHitVolumeDefinition& Definition = Profile->Volumes[VolumeIndex];
	AADCharacterBase* OwnerCharacter = GetOwnerCharacter();

	switch (Definition.AnchorMode)
	{
	case EADHitAnchorMode::MeshBoneOrSocketFollow:
		{
			FTransform IgnoredTransform;
			if (!ResolveNamedMeshTransform(Window, Definition.AnchorName, IgnoredTransform))
			{
				State.bEnabled = false;
				UE_LOG(LogActionDemo, Warning,
					TEXT("[ActionDemo] Hit volume disabled: missing mesh anchor. Profile=%s Volume=%d Anchor=%s"),
					*GetNameSafe(Profile), VolumeIndex, *Definition.AnchorName.ToString());
				return false;
			}
		}
		break;
	case EADHitAnchorMode::MeshSegmentFollow:
		{
			FTransform IgnoredStart;
			FTransform IgnoredEnd;
			if (!ResolveNamedMeshTransform(Window, Definition.AnchorName, IgnoredStart)
				|| !ResolveNamedMeshTransform(Window, Definition.SecondaryAnchorName, IgnoredEnd))
			{
				State.bEnabled = false;
				UE_LOG(LogActionDemo, Warning,
					TEXT("[ActionDemo] Hit volume disabled: missing segment anchor. Profile=%s Volume=%d Start=%s End=%s"),
					*GetNameSafe(Profile), VolumeIndex, *Definition.AnchorName.ToString(), *Definition.SecondaryAnchorName.ToString());
				return false;
			}
		}
		break;
	case EADHitAnchorMode::OwnerWorldSnapshot:
		State.SnapshotAnchorTransform = OwnerCharacter != nullptr ? OwnerCharacter->GetActorTransform() : FTransform::Identity;
		break;
	case EADHitAnchorMode::LockedTargetWorldSnapshot:
		if (Window.SourceContext.AttackTargetCharacter == nullptr || Window.SourceContext.AttackTargetCharacter->IsDead())
		{
			State.bEnabled = false;
			UE_LOG(
				LogActionDemo,
				Warning,
				TEXT("[ActionDemo] Hit volume disabled: locked-target snapshot has no valid target. Profile=%s Volume=%d"),
				*GetNameSafe(Profile),
				VolumeIndex);
			return false;
		}
		State.SnapshotAnchorTransform = Window.SourceContext.AttackTargetCharacter->GetActorTransform();
		break;
	default:
		break;
	}

	return true;
}

bool UADHitDetectionComponent::ResolveVolumeShape(
	const FActiveHitWindow& Window,
	const int32 VolumeIndex,
	FResolvedHitShape& OutShape) const
{
	const UADHitDetectionProfile* Profile = Window.Profile.Get();
	if (Profile == nullptr || !Profile->Volumes.IsValidIndex(VolumeIndex) || !Window.VolumeStates.IsValidIndex(VolumeIndex)
		|| !Window.VolumeStates[VolumeIndex].bEnabled)
	{
		return false;
	}

	const FADHitVolumeDefinition& Definition = Profile->Volumes[VolumeIndex];
	const FActiveVolumeState& State = Window.VolumeStates[VolumeIndex];
	const AADCharacterBase* OwnerCharacter = GetOwnerCharacter();
	FTransform AnchorTransform = FTransform::Identity;

	switch (Definition.AnchorMode)
	{
	case EADHitAnchorMode::MeshBoneOrSocketFollow:
		if (!ResolveNamedMeshTransform(Window, Definition.AnchorName, AnchorTransform))
		{
			return false;
		}
		break;
	case EADHitAnchorMode::OwnerRootFollow:
		if (OwnerCharacter == nullptr)
		{
			return false;
		}
		AnchorTransform = OwnerCharacter->GetActorTransform();
		break;
	case EADHitAnchorMode::OwnerWorldSnapshot:
	case EADHitAnchorMode::LockedTargetWorldSnapshot:
		AnchorTransform = State.SnapshotAnchorTransform;
		break;
	case EADHitAnchorMode::MeshSegmentFollow:
		{
			FTransform StartTransform;
			FTransform EndTransform;
			if (!ResolveNamedMeshTransform(Window, Definition.AnchorName, StartTransform)
				|| !ResolveNamedMeshTransform(Window, Definition.SecondaryAnchorName, EndTransform))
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
			if (AxisZ.IsNearlyZero() && OwnerCharacter != nullptr)
			{
				const FVector OwnerUp = OwnerCharacter->GetActorUpVector();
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

bool UADHitDetectionComponent::ResolveNamedMeshTransform(
	const FActiveHitWindow& Window,
	const FName Name,
	FTransform& OutTransform) const
{
	USkeletalMeshComponent* MeshComponent = Window.SourceMeshComponent.Get();
	if (MeshComponent == nullptr || Name.IsNone()
		|| (!MeshComponent->DoesSocketExist(Name) && MeshComponent->GetBoneIndex(Name) == INDEX_NONE))
	{
		return false;
	}
	OutTransform = MeshComponent->GetSocketTransform(Name, RTS_World);
	return true;
}

void UADHitDetectionComponent::EvaluateVolume(const int32 NotifyInstanceID, const int32 VolumeIndex)
{
	FActiveHitWindow* Window = ActiveWindows.Find(NotifyInstanceID);
	if (Window == nullptr || !Window->VolumeStates.IsValidIndex(VolumeIndex) || Window->Profile.Get() == nullptr
		|| !Window->Profile->Volumes.IsValidIndex(VolumeIndex))
	{
		return;
	}

	FResolvedHitShape CurrentShape;
	if (!ResolveVolumeShape(*Window, VolumeIndex, CurrentShape))
	{
		return;
	}

	FActiveVolumeState& State = Window->VolumeStates[VolumeIndex];
	FResolvedHitShape PreviousShape = CurrentShape;
	if (State.bHasPreviousPose)
	{
		PreviousShape.Transform = State.PreviousTransform;
		PreviousShape.HalfExtent = State.PreviousHalfExtent;
		PreviousShape.SphereRadius = State.PreviousSphereRadius;
		PreviousShape.CapsuleRadius = State.PreviousCapsuleRadius;
		PreviousShape.CapsuleHalfHeight = State.PreviousCapsuleHalfHeight;
	}

	const FADHitVolumeDefinition Definition = Window->Profile->Volumes[VolumeIndex];
	const float TranslationDistance = FVector::Distance(PreviousShape.Transform.GetLocation(), CurrentShape.Transform.GetLocation());
	const float AngularDistance = PreviousShape.Transform.GetRotation().AngularDistance(CurrentShape.Transform.GetRotation());
	const int32 ConfiguredMaxSubsteps = FMath::Clamp(Window->Profile->MaxSubstepsPerFrame, 1, HardMaxSubsteps);
	bool bSamplingClamped = false;
	const int32 SubstepCount = CalculateSamplingSubsteps(
		TranslationDistance,
		AngularDistance,
		FMath::Max(GetShapeReach(Definition, PreviousShape), GetShapeReach(Definition, CurrentShape)),
		Window->Profile->MaxPathError,
		ConfiguredMaxSubsteps,
		bSamplingClamped);

	if (bSamplingClamped && !State.bClampWarningEmitted)
	{
		State.bClampWarningEmitted = true;
		UE_LOG(
			LogActionDemo,
			Warning,
			TEXT("[ActionDemo] Hit sampling clamped. Profile=%s NotifyID=%d Action=%s Serial=%d Volume=%d Required=%d Max=%d"),
			*GetNameSafe(Window->Profile.Get()),
			NotifyInstanceID,
			*Window->SourceContext.SourceActionTag.ToString(),
			Window->SourceContext.SourceActionSerial,
			VolumeIndex,
			FMath::CeilToInt((TranslationDistance + AngularDistance * FMath::Max(
				GetShapeReach(Definition, PreviousShape), GetShapeReach(Definition, CurrentShape)))
				/ FMath::Max(1.0f, Window->Profile->MaxPathError)),
			ConfiguredMaxSubsteps);
	}

	TArray<FHitResult> HitResults;
	for (int32 SubstepIndex = 1; SubstepIndex <= SubstepCount; ++SubstepIndex)
	{
		ExecuteShapeSweep(
			NotifyInstanceID,
			Definition,
			PreviousShape,
			CurrentShape,
			SubstepIndex,
			SubstepCount,
			HitResults);
	}

	State.PreviousTransform = CurrentShape.Transform;
	State.PreviousHalfExtent = CurrentShape.HalfExtent;
	State.PreviousSphereRadius = CurrentShape.SphereRadius;
	State.PreviousCapsuleRadius = CurrentShape.CapsuleRadius;
	State.PreviousCapsuleHalfHeight = CurrentShape.CapsuleHalfHeight;
	State.bHasPreviousPose = true;

	for (const FHitResult& HitResult : HitResults)
	{
		ProcessHitResult(NotifyInstanceID, HitResult.GetActor(), HitResult);
	}
}

void UADHitDetectionComponent::ExecuteShapeSweep(
	const int32 NotifyInstanceID,
	const FADHitVolumeDefinition& Definition,
	const FResolvedHitShape& StartShape,
	const FResolvedHitShape& EndShape,
	const int32 SubstepIndex,
	const int32 SubstepCount,
	TArray<FHitResult>& OutHitResults) const
{
	const FActiveHitWindow* Window = ActiveWindows.Find(NotifyInstanceID);
	UWorld* World = GetWorld();
	AADCharacterBase* OwnerCharacter = GetOwnerCharacter();
	if (Window == nullptr || Window->Profile.Get() == nullptr || World == nullptr || OwnerCharacter == nullptr)
	{
		return;
	}

	const float PreviousAlpha = static_cast<float>(SubstepIndex - 1) / static_cast<float>(SubstepCount);
	const float CurrentAlpha = static_cast<float>(SubstepIndex) / static_cast<float>(SubstepCount);
	FResolvedHitShape SegmentStart = EndShape;
	FResolvedHitShape SegmentEnd = EndShape;
	SegmentStart.Transform = InterpolateTransform(StartShape.Transform, EndShape.Transform, PreviousAlpha);
	SegmentEnd.Transform = InterpolateTransform(StartShape.Transform, EndShape.Transform, CurrentAlpha);
	SegmentEnd.HalfExtent = FMath::Lerp(StartShape.HalfExtent, EndShape.HalfExtent, CurrentAlpha);
	SegmentEnd.SphereRadius = FMath::Lerp(StartShape.SphereRadius, EndShape.SphereRadius, CurrentAlpha);
	SegmentEnd.CapsuleRadius = FMath::Lerp(StartShape.CapsuleRadius, EndShape.CapsuleRadius, CurrentAlpha);
	SegmentEnd.CapsuleHalfHeight = FMath::Lerp(StartShape.CapsuleHalfHeight, EndShape.CapsuleHalfHeight, CurrentAlpha);

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ADHitDetectionSweep), false, OwnerCharacter);
	QueryParams.AddIgnoredActor(OwnerCharacter);
	TArray<FHitResult> SegmentHits;
	World->SweepMultiByChannel(
		SegmentHits,
		SegmentStart.Transform.GetLocation(),
		SegmentEnd.Transform.GetLocation(),
		SegmentEnd.Transform.GetRotation(),
		Window->Profile->TraceChannel.GetValue(),
		MakeCollisionShape(Definition, SegmentEnd),
		QueryParams);
	OutHitResults.Append(SegmentHits);

	const int32 DebugLevel = CVarADHitDetectionDebug.GetValueOnGameThread();
	if (DebugLevel <= 0)
	{
		return;
	}

	const FColor DebugColor = DebugLevel >= 2 ? FColor::Orange : FColor::Red;
	switch (Definition.Shape)
	{
	case EADHitVolumeShape::Sphere:
		DrawDebugSphere(World, SegmentEnd.Transform.GetLocation(), SegmentEnd.SphereRadius, 16, DebugColor, false, 0.08f);
		break;
	case EADHitVolumeShape::Capsule:
		DrawDebugCapsule(World, SegmentEnd.Transform.GetLocation(), SegmentEnd.CapsuleHalfHeight, SegmentEnd.CapsuleRadius,
			SegmentEnd.Transform.GetRotation(), DebugColor, false, 0.08f);
		break;
	case EADHitVolumeShape::Box:
		DrawDebugBox(World, SegmentEnd.Transform.GetLocation(), SegmentEnd.HalfExtent, SegmentEnd.Transform.GetRotation(),
			DebugColor, false, 0.08f);
		break;
	}
	if (DebugLevel >= 2)
	{
		DrawDebugLine(World, SegmentStart.Transform.GetLocation(), SegmentEnd.Transform.GetLocation(), FColor::Yellow,
			false, 0.08f, 0, 1.0f);
	}
}

FCollisionShape UADHitDetectionComponent::MakeCollisionShape(
	const FADHitVolumeDefinition& Definition,
	const FResolvedHitShape& Shape) const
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

float UADHitDetectionComponent::GetShapeReach(
	const FADHitVolumeDefinition& Definition,
	const FResolvedHitShape& Shape) const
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

bool UADHitDetectionComponent::IsCandidateObstructed(
	const FActiveHitWindow& Window,
	const AADCharacterBase* TargetCharacter,
	const FVector& QueryOrigin) const
{
	const UADHitDetectionProfile* Profile = Window.Profile.Get();
	UWorld* World = GetWorld();
	AADCharacterBase* OwnerCharacter = GetOwnerCharacter();
	if (Profile == nullptr || !Profile->bRequireLineOfSight || World == nullptr || OwnerCharacter == nullptr || TargetCharacter == nullptr)
	{
		return false;
	}

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ADHitDetectionObstruction), false, OwnerCharacter);
	QueryParams.AddIgnoredActor(OwnerCharacter);
	QueryParams.AddIgnoredActor(TargetCharacter);
	return World->LineTraceTestByChannel(QueryOrigin, TargetCharacter->GetActorLocation(), ECC_Visibility, QueryParams);
}

bool UADHitDetectionComponent::ProcessHitResult(
	const int32 NotifyInstanceID,
	AActor* ExplicitHitActor,
	const FHitResult& HitResult)
{
	FActiveHitWindow* Window = ActiveWindows.Find(NotifyInstanceID);
	AADCharacterBase* OwnerCharacter = GetOwnerCharacter();
	AADCharacterBase* TargetCharacter = Cast<AADCharacterBase>(ExplicitHitActor != nullptr ? ExplicitHitActor : HitResult.GetActor());
	if (Window == nullptr || OwnerCharacter == nullptr || TargetCharacter == nullptr || TargetCharacter == OwnerCharacter
		|| OwnerCharacter->IsDead() || TargetCharacter->IsDead() || !IsWindowContextCurrent(*Window))
	{
		return false;
	}

	const TObjectKey<AActor> TargetKey(TargetCharacter);
	if (Window->HitActors.Contains(TargetKey))
	{
		return false;
	}

	const FVector QueryOrigin = HitResult.TraceStart.IsNearlyZero()
		? OwnerCharacter->GetActorLocation()
		: FVector(HitResult.TraceStart);
	if (IsCandidateObstructed(*Window, TargetCharacter, QueryOrigin))
	{
		return false;
	}

	Window->HitActors.Add(TargetKey);
	const FADHitSourceContext SourceContext = Window->SourceContext;

	FADCombatHitEventData HitData;
	HitData.InstigatorCharacter = OwnerCharacter;
	HitData.TargetCharacter = TargetCharacter;
	HitData.SourceActionTag = SourceContext.SourceActionTag;
	HitData.SourceActionSerial = SourceContext.SourceActionSerial;
	HitData.HitEventTag = SourceContext.HitEventTag;
	HitData.DamageEffectClass = SourceContext.DamageEffectClass;
	HitData.DamageScale = SourceContext.DamageScale;
	HitData.TargetReaction = SourceContext.TargetReaction;
	HitData.CombatAudioProfile = SourceContext.CombatAudioProfile;
	HitData.CombatVFXProfile = SourceContext.CombatVFXProfile;
	HitData.ImpactStrength = SourceContext.ImpactStrength;
	HitData.HitResult = HitResult;
	HitData.HitLocation = HitResult.bStartPenetrating
		? TargetCharacter->GetActorLocation()
		: FVector(HitResult.ImpactPoint);
	HitData.HitNormal = HitResult.ImpactNormal.IsNearlyZero() ? FVector::UpVector : HitResult.ImpactNormal;
	HitData.HitDirection = (TargetCharacter->GetActorLocation() - OwnerCharacter->GetActorLocation()).GetSafeNormal();
	HitData.bHitLockedTarget = SourceContext.AttackTargetCharacter == TargetCharacter;

	UE_LOG(
		LogActionDemo,
		Log,
		TEXT("[ActionDemo] Hit confirmed. Profile=%s NotifyID=%d Source=%s Target=%s Action=%s Serial=%d Event=%s"),
		*GetNameSafe(Window->Profile.Get()), NotifyInstanceID, *OwnerCharacter->GetName(), *TargetCharacter->GetName(),
		*HitData.SourceActionTag.ToString(), HitData.SourceActionSerial, *HitData.HitEventTag.ToString());

	if (CVarADHitDetectionDebug.GetValueOnGameThread() >= 2 && GetWorld() != nullptr)
	{
		DrawDebugPoint(GetWorld(), HitData.HitLocation, 14.0f, FColor::Green, false, 0.5f);
	}

	OnHitConfirmed.Broadcast(HitData);
	if (UADCombatComponent* CombatComponent = OwnerCharacter->GetCombatComponent())
	{
		CombatComponent->HandleHitConfirmed(HitData);
	}
	return true;
}

void UADHitDetectionComponent::SpawnWindowProjectile(const int32 NotifyInstanceID)
{
	FActiveHitWindow* Window = ActiveWindows.Find(NotifyInstanceID);
	UADHitDetectionProfile* Profile = Window != nullptr ? Window->Profile.Get() : nullptr;
	UWorld* World = GetWorld();
	if (Window == nullptr || Profile == nullptr || Profile->ProjectileClass == nullptr || World == nullptr)
	{
		UE_LOG(LogActionDemo, Warning, TEXT("[ActionDemo] Projectile hit window skipped: invalid profile projectile configuration."));
		return;
	}

	FTransform SpawnAnchor = GetOwnerCharacter() != nullptr ? GetOwnerCharacter()->GetActorTransform() : FTransform::Identity;
	if (!Profile->ProjectileSpawnAnchorName.IsNone()
		&& !ResolveNamedMeshTransform(*Window, Profile->ProjectileSpawnAnchorName, SpawnAnchor))
	{
		UE_LOG(LogActionDemo, Warning, TEXT("[ActionDemo] Projectile hit window skipped: missing spawn anchor. Profile=%s Anchor=%s"),
			*GetNameSafe(Profile), *Profile->ProjectileSpawnAnchorName.ToString());
		return;
	}

	const FTransform SpawnTransform = Profile->ProjectileSpawnOffset * SpawnAnchor;
	AADCombatProjectile* Projectile = World->SpawnActorDeferred<AADCombatProjectile>(
		Profile->ProjectileClass,
		SpawnTransform,
		GetOwnerCharacter(),
		GetOwnerCharacter(),
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Projectile == nullptr)
	{
		return;
	}
	Projectile->InitializeProjectile(this, NotifyInstanceID, Window->SourceContext);
	Projectile->FinishSpawning(SpawnTransform);
	Window->Projectile = Projectile;
}

void UADHitDetectionComponent::EndHitWindowInternal(const int32 NotifyInstanceID)
{
	FActiveHitWindow* Window = ActiveWindows.Find(NotifyInstanceID);
	if (Window == nullptr)
	{
		return;
	}

	if (AADCombatProjectile* Projectile = Window->Projectile.Get())
	{
		Projectile->Destroy();
	}
	UE_LOG(
		LogActionDemo,
		Log,
		TEXT("[ActionDemo] Hit window end. Profile=%s NotifyID=%d Action=%s Serial=%d"),
		*GetNameSafe(Window->Profile.Get()), NotifyInstanceID, *Window->SourceContext.SourceActionTag.ToString(),
		Window->SourceContext.SourceActionSerial);
	ActiveWindows.Remove(NotifyInstanceID);
}
