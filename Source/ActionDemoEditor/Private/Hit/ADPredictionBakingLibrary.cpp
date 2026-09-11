#include "Hit/ADPredictionBakingLibrary.h"
#include "Components/Combat/ADAttackPredictionData.h"
#include "AbilitySystem/Data/ADCombatActionData.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Animation/Notifies/ADAnimNotifyState_HitDetection.h"
#include "UObject/SavePackage.h"
#include "Misc/PackageName.h"

namespace
{
	bool SampleAnchor(const UAnimSequence* Sequence, float Time, FName Name, FTransform& Out)
	{
		const USkeleton* Skeleton = Sequence->GetSkeleton();
		const USkeletalMeshSocket* Socket = Skeleton->FindSocket(Name);
		const FName Bone = Socket ? Socket->BoneName : Name;
		const auto& Ref = Skeleton->GetReferenceSkeleton();
		int32 Index = Ref.FindBoneIndex(Bone);
		if (Index == INDEX_NONE) return false;
		Out = Socket ? Socket->GetSocketLocalTransform() : FTransform::Identity;
		while (Index != INDEX_NONE)
		{
			FTransform Local;
			Sequence->GetBoneTransform(Local, FSkeletonPoseBoneIndex(Index), FAnimExtractContext(Time), true);
			// 角色位移另由 Montage 根运动推进，锚点中不能再累计同一份根位移。
			if (Index == 0 && Sequence->bEnableRootMotion) Local = Ref.GetRefBonePose()[0];
			Out = Out * Local; Index = Ref.GetParentIndex(Index);
		}
		return true;
	}
}
bool UADPredictionBakingLibrary::Bake(UADCombatActionData* Action, const FString& PackagePath, FString& Error)
{
	Error.Reset();
	UAnimMontage* Montage = Action ? Action->AttackMontage.Get() : nullptr;
	if (!Montage || Montage->SlotAnimTracks.Num() != 1) { Error = TEXT("Requires a single-slot attack Montage"); return false; }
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
		const int32 Steps = FMath::CeilToInt((W.End - W.Start) * 120.f);
		for (int32 I = 0; I <= Steps; ++I)
		{
			FADAttackTrajectorySample Sample;
			Sample.Time = FMath::Min(W.End, W.Start + I / 120.f);
			// Float rounding can make ceil(duration * 120) emit the clamped endpoint
			// twice. Prediction requires strictly increasing sample times.
			if (!W.Samples.IsEmpty() && Sample.Time <= W.Samples.Last().Time) continue;
			const auto* Segment = Montage->SlotAnimTracks[0].AnimTrack.GetSegmentAtTime(FMath::Min(Sample.Time, Montage->GetPlayLength() - KINDA_SMALL_NUMBER));
			const auto* Sequence = Segment ? Cast<UAnimSequence>(Segment->GetAnimReference()) : nullptr;
			if (!Sequence || Sequence->IsValidAdditive()) { Error = TEXT("Requires non-additive AnimSequence segments"); return false; }
			const float SequenceTime = Segment->ConvertTrackPosToAnimPos(Sample.Time);
			for (const auto& Def : W.Profile->Volumes)
			{
				FTransform A = FTransform::Identity, B = FTransform::Identity;
				if (Def.AnchorMode == EADHitAnchorMode::MeshBoneOrSocketFollow || Def.AnchorMode == EADHitAnchorMode::MeshSegmentFollow)
				{
					if (!SampleAnchor(Sequence, SequenceTime, Def.AnchorName, A)
						|| (Def.AnchorMode == EADHitAnchorMode::MeshSegmentFollow && !SampleAnchor(Sequence, SequenceTime, Def.SecondaryAnchorName, B)))
					{ Error = TEXT("Missing bone/socket; mesh-only or procedural anchors unsupported"); return false; }
				}
				Sample.Anchors.Add(A); Sample.SecondaryAnchors.Add(B);
			}
			W.Samples.Add(MoveTemp(Sample));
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
