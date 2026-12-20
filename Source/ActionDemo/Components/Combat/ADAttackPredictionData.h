#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Components/Combat/ADHitDetectionProfile.h"
#include "Components/Combat/ADHitWindowIdentity.h"
#include "ADAttackPredictionData.generated.h"

class UAnimMontage;
class UAnimNotifyState;


USTRUCT()
struct ACTIONDEMO_API FADAttackTrajectorySample
{
	GENERATED_BODY()
	UPROPERTY() float Time = 0;
	/** 无根位移的组件空间锚点；Owner 类锚点不读取本数组。 */
	UPROPERTY() TArray<FTransform> Anchors;
	UPROPERTY() TArray<FTransform> SecondaryAnchors;
};

USTRUCT()
struct ACTIONDEMO_API FADAttackTrajectoryWindow
{
	GENERATED_BODY()
	UPROPERTY() int32 NotifyIndex = INDEX_NONE;
	UPROPERTY() TObjectPtr<UADHitDetectionProfile> Profile;
	UPROPERTY() float Start = 0;
	UPROPERTY() float End = 0;
	UPROPERTY() TArray<FADAttackTrajectorySample> Samples;

	/** 在两个烘焙姿态间插值，返回不含角色根运动的 Mesh 组件空间锚点。 */
	bool SampleAnchor(float Time, int32 VolumeIndex, bool bSecondary, FTransform& OutAnchor) const;
};

/** 机械生成的预测缓存；Montage/通知/Profile 才是事实源。 */
UCLASS(BlueprintType)
class ACTIONDEMO_API UADAttackPredictionData : public UDataAsset
{
	GENERATED_BODY()
public:
	/** 烘焙和查询共用的基础频率。高速区间允许插入额外姿态。 */
	static constexpr float BaseSampleRate = 120.f;

	UPROPERTY(VisibleAnywhere) TObjectPtr<UAnimMontage> Montage;
	UPROPERTY(VisibleAnywhere) FString SourceFingerprint;
	UPROPERTY(VisibleAnywhere) TArray<FADAttackTrajectoryWindow> Windows;
	UPROPERTY(VisibleAnywhere) FString UnsupportedReason;
	static FString ComputeFingerprint(const UAnimMontage* Source);
	bool IsCurrent() const;
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
