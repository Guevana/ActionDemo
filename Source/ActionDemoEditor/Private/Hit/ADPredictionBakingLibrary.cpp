#include "Hit/ADPredictionBakingLibrary.h"
#include "Components/Combat/ADAttackPredictionData.h"
#include "Components/Combat/ADHitGeometry.h"
#include "AbilitySystem/Data/ADCombatActionData.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "AnimPose.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Animation/Notifies/ADAnimNotifyState_HitDetection.h"
#include "UObject/SavePackage.h"
#include "Misc/PackageName.h"

namespace
{
	bool SampleAnchor(const FAnimPose& Pose, const USkeleton& Skeleton, FName Name, FTransform& Out)
	{
		const USkeletalMeshSocket* Socket = Skeleton.FindSocket(Name);
		const FName Bone = Socket ? Socket->BoneName : Name;
		if (Skeleton.GetReferenceSkeleton().FindBoneIndex(Bone) == INDEX_NONE) return false;
		const FTransform BonePose = UAnimPoseExtensions::GetBonePose(Pose, Bone, EAnimPoseSpaces::World);
		Out = Socket ? Socket->GetSocketLocalTransform() * BonePose : BonePose;
		return Out.IsValid();
	}

	// 120 Hz 两个样本间可能跨过高速翻腕。比较真实中点与两端插值的形状，
	// 让缓存插值只花费路径容差的一部分，留出运行时旋转和扫掠的误差余量。
	bool NeedsRefinement(const UADHitDetectionProfile& Profile, const FADAttackTrajectorySample& A,
		const FADAttackTrajectorySample& Mid, const FADAttackTrajectorySample& B)
	{
		const double Tolerance = FMath::Max(1.f, Profile.MaxPathError) * .25;
		for (int32 I = 0; I < Profile.Volumes.Num(); ++I)
		{
			const auto& Def = Profile.Volumes[I];
			if (Def.AnchorMode != EADHitAnchorMode::MeshBoneOrSocketFollow && Def.AnchorMode != EADHitAnchorMode::MeshSegmentFollow) continue;
			auto Resolve = [&](const FADAttackTrajectorySample& Sample, FADResolvedHitShape& Shape)
			{
				return FADHitGeometry::Resolve(Def, FTransform::Identity, FTransform::Identity, [&](FName Name, FTransform& Anchor)
				{
					Anchor = Name == Def.AnchorName ? Sample.Anchors[I] : Sample.SecondaryAnchors[I];
					return true;
				}, Shape);
			};
			FADResolvedHitShape Start, End, Actual;
			if (!Resolve(A, Start) || !Resolve(B, End) || !Resolve(Mid, Actual)) return true;
			const auto Interpolated = FADHitGeometry::Interpolate(Start, End, .5f);
			const double Angle = Actual.Transform.GetRotation().AngularDistance(Interpolated.Transform.GetRotation());
			const double Error = FVector::Dist(Actual.Transform.GetLocation(), Interpolated.Transform.GetLocation())
				+ FVector::Dist(Actual.HalfExtent, Interpolated.HalfExtent)
				+ Angle * FMath::Max(FADHitGeometry::Reach(Def, Actual), FADHitGeometry::Reach(Def, Interpolated));
			if (Error > Tolerance) return true;
		}
		return false;
	}
}

bool UADPredictionBakingLibrary::Bake(UADCombatActionData* Action, const FString& PackagePath, FString& Error)
{
	Error.Reset();
	UAnimMontage* Montage = Action ? Action->AttackMontage.Get() : nullptr;
	if (!Montage || Montage->SlotAnimTracks.Num() != 1) { Error = TEXT("Requires a single-slot attack Montage"); return false; }
	// 按运行时骨架重定向和根锁定求值，不能直接拼接原始骨骼轨道。
	// 角色在世界中的根运动由 Query 单独推进。
	FAnimPoseEvaluationOptions Options;
	Options.EvaluationType = EAnimDataEvalType::Compressed;
	Options.bShouldRetarget = true;
	Options.bExtractRootMotion = true;
	Options.bIncorporateRootMotionIntoPose = false;
	Options.bEvaluateCurves = false;
	Options.OptionalSkeletalMesh = Montage->GetPreviewMesh(false);
	TArray<FADAttackTrajectoryWindow> Windows;
	for (const auto& Event : Montage->Notifies)
	{
		if (Event.NotifyStateClass && Event.NotifyStateClass->GetClass()->GetName().Contains(TEXT("MotionWarping")))
		{ Error = TEXT("Dynamic MotionWarping trajectory is unsupported"); return false; }
		auto* Hit = Cast<UADAnimNotifyState_HitDetection>(Event.NotifyStateClass);
		if (!Hit) continue;
		if (!Hit->HitProfile || Hit->HitProfile->Mode != EADHitDetectionMode::VolumeSet)
		{ Error = TEXT("Prediction requires VolumeSet HitProfile"); return false; }
		FADAttackTrajectoryWindow W; W.NotifyIndex = int32(&Event - Montage->Notifies.GetData()); W.Profile = Hit->HitProfile; W.Start = Event.GetTriggerTime(); W.End = Event.GetEndTriggerTime();
		if (W.End <= W.Start) { Error = TEXT("Empty hit window"); return false; }
		auto Evaluate = [&](float Time, FADAttackTrajectorySample& Sample)
		{
			Sample.Time = Time;
			const auto* Segment = Montage->SlotAnimTracks[0].AnimTrack.GetSegmentAtTime(FMath::Min(Sample.Time, Montage->GetPlayLength() - KINDA_SMALL_NUMBER));
			const auto* Sequence = Segment ? Cast<UAnimSequence>(Segment->GetAnimReference()) : nullptr;
			if (!Sequence || Sequence->IsValidAdditive()) { Error = TEXT("Requires non-additive AnimSequence segments"); return false; }
			const float SequenceTime = Segment->ConvertTrackPosToAnimPos(Sample.Time);
			FAnimPose Pose;
			UAnimPoseExtensions::GetAnimPoseAtTime(Sequence, SequenceTime, Options, Pose);
			if (!Pose.IsValid() || !Sequence->GetSkeleton()) { Error = TEXT("Unable to evaluate attack pose"); return false; }
			for (const auto& Def : W.Profile->Volumes)
			{
				FTransform A = FTransform::Identity, B = FTransform::Identity;
				if (Def.AnchorMode == EADHitAnchorMode::MeshBoneOrSocketFollow || Def.AnchorMode == EADHitAnchorMode::MeshSegmentFollow)
				{
					if (!SampleAnchor(Pose, *Sequence->GetSkeleton(), Def.AnchorName, A)
						|| (Def.AnchorMode == EADHitAnchorMode::MeshSegmentFollow && !SampleAnchor(Pose, *Sequence->GetSkeleton(), Def.SecondaryAnchorName, B)))
					{ Error = TEXT("Missing bone/socket; mesh-only or procedural anchors unsupported"); return false; }
				}
				Sample.Anchors.Add(A); Sample.SecondaryAnchors.Add(B);
			}
			return true;
		};
		auto Append = [&](auto&& Self, FADAttackTrajectorySample&& End, int32 Depth) -> bool
		{
			if (!W.Samples.IsEmpty())
			{
				const float MidTime = (W.Samples.Last().Time + End.Time) * .5f;
				if (MidTime > W.Samples.Last().Time && MidTime < End.Time)
				{
					FADAttackTrajectorySample Mid;
					if (!Evaluate(MidTime, Mid)) return false;
					if (NeedsRefinement(*W.Profile, W.Samples.Last(), Mid, End))
					{
						if (Depth >= 4)
						{
							Error = FString::Printf(TEXT("Discontinuous trajectory in %s at %.6fs"), *W.Profile->GetName(), MidTime);
							return false;
						}
						if (!Self(Self, MoveTemp(Mid), Depth + 1)) return false;
						return Self(Self, MoveTemp(End), Depth + 1);
					}
				}
			}
			W.Samples.Add(MoveTemp(End));
			return true;
		};

		const int32 Steps = FMath::CeilToInt((W.End - W.Start) * UADAttackPredictionData::BaseSampleRate);
		for (int32 I = 0; I <= Steps; ++I)
		{
			const float Time = I == Steps ? W.End : W.Start + I / UADAttackPredictionData::BaseSampleRate;
			if (!W.Samples.IsEmpty() && Time <= W.Samples.Last().Time) continue;
			FADAttackTrajectorySample Sample;
			if (!Evaluate(Time, Sample) || !Append(Append, MoveTemp(Sample), 0)) return false;
		}
		Windows.Add(MoveTemp(W));
	}
	if (Windows.IsEmpty()) { Error = TEXT("No Montage hit windows"); return false; }
	UPackage* Package = CreatePackage(*PackagePath);
	// 重烘焙已存在的包前完整加载，避免 SavePackage 拒绝覆盖未完整加载的包。
	Package->FullyLoad();
	auto* Data = FindObject<UADAttackPredictionData>(Package, *FPackageName::GetLongPackageAssetName(PackagePath));
	if (!Data) Data = NewObject<UADAttackPredictionData>(Package, *FPackageName::GetLongPackageAssetName(PackagePath), RF_Public | RF_Standalone);
	Data->Modify(); Data->Montage = Montage; Data->Windows = MoveTemp(Windows); Data->UnsupportedReason.Reset();
	Data->SourceFingerprint = UADAttackPredictionData::ComputeFingerprint(Montage);
	Action->Modify(); Action->AttackPredictionData = Data; Action->MarkPackageDirty();
	Data->MarkPackageDirty();
	FSavePackageArgs Args; Args.TopLevelFlags = RF_Public | RF_Standalone; Args.SaveFlags = SAVE_NoError;
	const bool bSaved = UPackage::SavePackage(Package, Data, *FPackageName::LongPackageNameToFilename(PackagePath, FPackageName::GetAssetPackageExtension()), Args);
	if (!bSaved) Error = FString::Printf(TEXT("Could not save prediction package: %s"), *PackagePath);
	return bSaved;
}
