#include "Components/Combat/ADAttackPredictionData.h"
#include "Algo/BinarySearch.h"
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

bool FADAttackTrajectoryWindow::SampleAnchor(float Time, int32 VolumeIndex, bool bSecondary, FTransform& OutAnchor) const
{
	if (Samples.IsEmpty() || !FMath::IsFinite(Time)) return false;
	const int32 Upper = FMath::Min(Algo::LowerBoundBy(Samples, Time, &FADAttackTrajectorySample::Time), Samples.Num() - 1);
	const auto& A = Samples[FMath::Max(0, Upper - 1)];
	const auto& B = Samples[Upper];
	const auto& From = bSecondary ? A.SecondaryAnchors : A.Anchors;
	const auto& To = bSecondary ? B.SecondaryAnchors : B.Anchors;
	if (!From.IsValidIndex(VolumeIndex) || !To.IsValidIndex(VolumeIndex)) return false;
	const float Alpha = B.Time > A.Time ? FMath::Clamp((Time - A.Time) / (B.Time - A.Time), 0.f, 1.f) : 0.f;
	OutAnchor.Blend(From[VolumeIndex], To[VolumeIndex], Alpha);
	return true;
}

FString UADAttackPredictionData::ComputeFingerprint(const UAnimMontage* Source)
{
	if (!Source) return FString();
	FString Text = TEXT("ADPrediction-v3-120Hz-Adaptive");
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
	// 指纹只描述源资产。缓存还须逐刀匹配源通知，避免漏刀、重复窗口或时间漂移。
	int32 WindowIndex = 0;
	for (int32 NotifyIndex = 0; NotifyIndex < Montage->Notifies.Num(); ++NotifyIndex)
	{
		const FAnimNotifyEvent& Event = Montage->Notifies[NotifyIndex];
		const auto* Notify = Cast<UADAnimNotifyState_HitDetection>(Event.NotifyStateClass);
		if (!Notify) continue;
		if (!Windows.IsValidIndex(WindowIndex)) return false;
		const auto& Window = Windows[WindowIndex++];
		if (Window.NotifyIndex != NotifyIndex || !Window.Profile || Notify->HitProfile != Window.Profile
			|| !FMath::IsNearlyEqual(Window.Start, Event.GetTriggerTime())
			|| !FMath::IsNearlyEqual(Window.End, Event.GetEndTriggerTime())
			|| Window.End <= Window.Start || Window.Samples.Num() < 2)
		{
			return false;
		}
		float Previous = Window.Start - 1.f / BaseSampleRate;
		for (const auto& Sample : Window.Samples)
		{
			if (!FMath::IsFinite(Sample.Time) || Sample.Time <= Previous
				|| Sample.Time - Previous > 1.f / BaseSampleRate + KINDA_SMALL_NUMBER
				|| Sample.Anchors.Num() != Window.Profile->Volumes.Num()
				|| Sample.SecondaryAnchors.Num() != Window.Profile->Volumes.Num()) return false;
			for (int32 I = 0; I < Sample.Anchors.Num(); ++I)
			{
				if (!Sample.Anchors[I].IsValid() || !Sample.SecondaryAnchors[I].IsValid()) return false;
			}
			Previous = Sample.Time;
		}
		if (!FMath::IsNearlyEqual(Window.Samples[0].Time, Window.Start) || !FMath::IsNearlyEqual(Window.Samples.Last().Time, Window.End)) return false;
	}
	return WindowIndex == Windows.Num()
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
