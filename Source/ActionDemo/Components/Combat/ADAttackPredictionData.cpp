#include "Components/Combat/ADAttackPredictionData.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimData/IAnimationDataModel.h"
#include "Animation/Skeleton.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "Animation/Notifies/ADAnimNotifyState_HitDetection.h"
#include "Misc/SecureHash.h"
#include "Misc/DataValidation.h"
#include "UObject/UnrealType.h"

namespace
{
	void AppendProperties(const UObject* Object, FString& Text)
	{
		if (!Object) return;
		Text += Object->GetPathName();
		for (TFieldIterator<FProperty> It(Object->GetClass()); It; ++It)
		{
			if (It->HasAnyPropertyFlags(CPF_Transient)) continue;
			FString Value;
			It->ExportText_InContainer(0, Value, Object, Object, const_cast<UObject*>(Object), PPF_None);
			Text += It->GetName() + Value;
		}
	}
}

FString UADAttackPredictionData::ComputeFingerprint(const UAnimMontage* Source)
{
	if (!Source) return FString();
	FString Text = TEXT("ADPrediction-v1-120Hz");
	AppendProperties(Source, Text);
	AppendProperties(Source->GetSkeleton(), Text);
	if (const USkeleton* Skeleton = Source->GetSkeleton())
	{
		// Socket 是独立 UObject；只导出 Skeleton 的引用无法发现其偏移变化。
		for (const auto& Socket : Skeleton->Sockets) AppendProperties(Socket, Text);
		for (const FTransform& Pose : Skeleton->GetReferenceSkeleton().GetRefBonePose()) Text += Pose.ToString();
	}
	for (const auto& Event : Source->Notifies)
	{
		Text += FString::Printf(TEXT("%.9f:%.9f"), Event.GetTriggerTime(), Event.GetEndTriggerTime());
		AppendProperties(Event.NotifyStateClass, Text);
		if (auto* Hit = Cast<UADAnimNotifyState_HitDetection>(Event.NotifyStateClass)) AppendProperties(Hit->HitProfile, Text);
	}
	for (const auto& Slot : Source->SlotAnimTracks)
		for (const auto& Segment : Slot.AnimTrack.AnimSegments)
		{
			const UAnimSequence* Sequence = Cast<UAnimSequence>(Segment.GetAnimReference());
			AppendProperties(Sequence, Text);
#if WITH_EDITOR
			if (Sequence && Sequence->GetDataModel()) Text += Sequence->GetDataModel()->GenerateGuid().ToString();
#endif
		}
	return FMD5::HashAnsiString(*Text);
}

bool UADAttackPredictionData::IsCurrent() const
{
	if (!Montage || !UnsupportedReason.IsEmpty() || Windows.IsEmpty()) return false;
	for (const auto& Window : Windows)
	{
		if (!Montage->Notifies.IsValidIndex(Window.NotifyIndex) || !Window.Profile || Window.End <= Window.Start || Window.Samples.Num() < 2) return false;
		const auto* Notify = Cast<UADAnimNotifyState_HitDetection>(Montage->Notifies[Window.NotifyIndex].NotifyStateClass);
		if (!Notify || Notify->HitProfile != Window.Profile) return false;
		float Previous = -FLT_MAX;
		for (const auto& Sample : Window.Samples)
		{
			if (!FMath::IsFinite(Sample.Time) || Sample.Time <= Previous
				|| Sample.Anchors.Num() != Window.Profile->Volumes.Num() || Sample.SecondaryAnchors.Num() != Window.Profile->Volumes.Num()) return false;
			Previous = Sample.Time;
		}
		if (!FMath::IsNearlyEqual(Window.Samples[0].Time, Window.Start) || !FMath::IsNearlyEqual(Window.Samples.Last().Time, Window.End)) return false;
	}
	return true
#if WITH_EDITOR
		&& SourceFingerprint == ComputeFingerprint(Montage)
#endif
		;
}

#if WITH_EDITOR
EDataValidationResult UADAttackPredictionData::IsDataValid(FDataValidationContext& Context) const
{
	if (!IsCurrent())
	{
		Context.AddError(FText::FromString(TEXT("预测数据缺失、过期或不支持：") + UnsupportedReason));
		return EDataValidationResult::Invalid;
	}
	return Super::IsDataValid(Context) == EDataValidationResult::Invalid ? EDataValidationResult::Invalid : EDataValidationResult::Valid;
}
#endif
