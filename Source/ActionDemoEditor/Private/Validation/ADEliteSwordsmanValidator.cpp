#include "Validation/ADEliteSwordsmanValidator.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimMontage.h"
#include "Animation/Skeleton.h"
#include "Animation/AnimData/IAnimationDataModel.h"
#include "Animation/Notifies/ADAnimNotifyState_HitDetection.h"
#include "Components/Combat/ADHitDetectionProfile.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Misc/DataValidation.h"

bool UADAssetValidator_EliteSwordsman::CanValidateAsset_Implementation(const FAssetData& AssetData, UObject* Asset, FDataValidationContext& Context) const
{
	return Asset && Asset->GetPathName().StartsWith(TEXT("/Game/ActionDemo/Enemies/EliteSwordsman/"))
		&& (Asset->IsA<UAnimMontage>() || (Asset->IsA<UAnimSequence>() && Asset->GetFName() == TEXT("AS_Elite_ArmorHit")));
}
EDataValidationResult UADAssetValidator_EliteSwordsman::ValidateLoadedAsset_Implementation(const FAssetData& AssetData, UObject* Asset, FDataValidationContext& Context)
{
	bool bValid = true;
	auto Error = [&](const FString& Text) { bValid = false; Context.AddError(FText::FromString(Text)); };
	const TSet<FName> FeedbackBones = {TEXT("neck_01"), TEXT("head")};
	if (auto* Sequence = Cast<UAnimSequence>(Asset))
	{
		if (Sequence->AdditiveAnimType != AAT_LocalSpaceBase || Sequence->RefPoseType != ABPT_RefPose || Sequence->bEnableRootMotion)
			Error(TEXT("强敌反馈必须是参考 Pose 上的局部加法，且关闭根运动。"));
		if (Sequence->GetSkeleton() && Sequence->GetDataModel())
		{
			const auto& Ref = Sequence->GetSkeleton()->GetReferenceSkeleton();
			TArray<FName> Names; Sequence->GetDataModel()->GetBoneTrackNames(Names);
			for (FName Name : Names)
			{
				if (FeedbackBones.Contains(Name)) continue;
				const int32 Index = Ref.FindBoneIndex(Name);
				if (Index == INDEX_NONE) { Error(TEXT("反馈包含不存在的骨骼。")); continue; }
				for (int32 Frame = 0; Frame < Sequence->GetDataModel()->GetNumberOfKeys(); ++Frame)
					if (!Sequence->GetDataModel()->GetBoneTrackTransform(Name, FFrameNumber(Frame)).Equals(Ref.GetRefBonePose()[Index], .001f))
					{ Error(FString::Printf(TEXT("局部反馈修改了禁止混合的骨骼 %s。"), *Name.ToString())); break; }
			}
		}
		else Error(TEXT("反馈缺少骨架或动画数据模型。"));
	}
	if (auto* Montage = Cast<UAnimMontage>(Asset))
	{
		if (!Montage->GetSkeleton()) Error(TEXT("强敌攻击缺少 Skeleton。"));
		else for (const auto& Event : Montage->Notifies)
		{
			if (!Event.Guid.IsValid()) Error(TEXT("强敌动画通知必须保存有效 GUID，保证预测缓存跨进程稳定。"));
			if (Event.NotifyStateClass && !(Event.NotifyStateClass->NotifyStateBehaviorFlags & static_cast<uint8>(EAnimNotifyStateBehaviorFlags::NoMergeOnConcurrentPlay)))
				Error(TEXT("强敌通知窗口必须禁止并发 Montage 合并生命周期。"));
			auto* Hit = Cast<UADAnimNotifyState_HitDetection>(Event.NotifyStateClass);
			if (!Hit || !Hit->HitProfile) continue;
			for (const auto& Volume : Hit->HitProfile->Volumes)
			{
				if (Volume.AnchorMode != EADHitAnchorMode::MeshBoneOrSocketFollow && Volume.AnchorMode != EADHitAnchorMode::MeshSegmentFollow)
				{ Error(TEXT("强敌命中体积必须跟随实际武器骨骼或 Skeleton Socket。")); continue; }
				for (FName Anchor : {Volume.AnchorName, Volume.SecondaryAnchorName})
				{
					if (Anchor.IsNone()) continue;
					const auto* Socket = Montage->GetSkeleton()->FindSocket(Anchor);
					const auto& Ref = Montage->GetSkeleton()->GetReferenceSkeleton();
					int32 Bone = Ref.FindBoneIndex(Socket ? Socket->BoneName : Anchor);
					if (Bone == INDEX_NONE) Error(FString::Printf(TEXT("预测锚点 %s 不在 Skeleton 上。"), *Anchor.ToString()));
					for (; Bone != INDEX_NONE; Bone = Ref.GetParentIndex(Bone))
						if (FeedbackBones.Contains(Ref.GetBoneName(Bone))) Error(TEXT("反馈混合骨骼不能包含武器锚点或其祖先。"));
				}
			}
		}
	}
	if (bValid) AssetPasses(Asset);
	return bValid ? EDataValidationResult::Valid : EDataValidationResult::Invalid;
}
