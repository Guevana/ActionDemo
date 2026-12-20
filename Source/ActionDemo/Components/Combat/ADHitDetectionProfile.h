#pragma once

#include "CoreMinimal.h"
#include "Components/Combat/ADCombatHitTypes.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "ADHitDetectionProfile.generated.h"

class AADCombatProjectile;

UENUM(BlueprintType)
enum class EADHitDetectionMode : uint8
{
	VolumeSet UMETA(DisplayName = "Volume Set"),
	WindowBoundProjectile UMETA(DisplayName = "Window-Bound Projectile")
};

UENUM(BlueprintType)
enum class EADHitVolumeShape : uint8
{
	Sphere,
	Capsule,
	Box
};

UENUM(BlueprintType)
enum class EADHitAnchorMode : uint8
{
	MeshBoneOrSocketFollow UMETA(DisplayName = "Mesh Bone/Socket (Follow)"),
	OwnerRootFollow UMETA(DisplayName = "Owner Root (Follow)"),
	OwnerWorldSnapshot UMETA(DisplayName = "Owner World Snapshot"),
	LockedTargetWorldSnapshot UMETA(DisplayName = "Locked Target World Snapshot"),
	MeshSegmentFollow UMETA(DisplayName = "Mesh Segment (Follow)")
};

/** 单个设计师命中体积。Capsule 的本地轴为 Z；MeshSegment 只允许 Box，并沿区间 X 轴自动计算长度。 */
USTRUCT(BlueprintType)
struct FADHitVolumeDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|Hit")
	EADHitVolumeShape Shape = EADHitVolumeShape::Box;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|Hit")
	EADHitAnchorMode AnchorMode = EADHitAnchorMode::OwnerRootFollow;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|Hit")
	FName AnchorName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|Hit")
	FName SecondaryAnchorName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|Hit")
	FTransform LocalTransform = FTransform::Identity;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|Hit", meta = (ClampMin = "0.0", EditCondition = "Shape == EADHitVolumeShape::Sphere", EditConditionHides))
	float SphereRadius = 60.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|Hit", meta = (ClampMin = "0.0", EditCondition = "Shape == EADHitVolumeShape::Capsule", EditConditionHides))
	float CapsuleRadius = 40.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|Hit", meta = (ClampMin = "0.0", EditCondition = "Shape == EADHitVolumeShape::Capsule", EditConditionHides))
	float CapsuleHalfHeight = 80.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|Hit", meta = (ClampMin = "0.0", EditCondition = "Shape == EADHitVolumeShape::Box || AnchorMode == EADHitAnchorMode::MeshSegmentFollow", EditConditionHides))
	FVector BoxHalfExtent = FVector(80.0f, 40.0f, 60.0f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|Hit", meta = (ClampMin = "0.0", EditCondition = "AnchorMode == EADHitAnchorMode::MeshSegmentFollow", EditConditionHides))
	float SegmentAxisPadding = 0.0f;
};

/** 动画窗口引用的命中判定资产；不保存运行时状态。 */
UCLASS(BlueprintType)
class ACTIONDEMO_API UADHitDetectionProfile : public UDataAsset
{
	GENERATED_BODY()

public:
	/** 默认预算仍为 16，仅为高速挥砍留出显式配置空间。真实检测与预测共用上限。 */
	static constexpr int32 HardMaxSubsteps = 64;

	UADHitDetectionProfile();
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="ActionDemo|Hit", meta=(DisplayName="卡肉 / Hit Stop"))
	FADHitStopSpec HitStop;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Hit")
	EADHitDetectionMode Mode = EADHitDetectionMode::VolumeSet;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Hit")
	FGameplayTag HitEventTag;

	/** 默认使用项目专用 ActionHit（GameTraceChannel1）。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Hit")
	TEnumAsByte<ECollisionChannel> TraceChannel = ECC_GameTraceChannel1;

	/** 命中候选与攻击者之间存在 Visibility 阻挡时丢弃该候选。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Hit")
	bool bRequireLineOfSight = true;

	/** 单次 Sweep 允许的旋转、尺寸和偏心弧线近似误差（厘米）。直线平移由 Sweep 连续覆盖。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Hit", meta = (ClampMin = "1.0"))
	float MaxPathError = 20.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Hit", meta = (ClampMin = "1", ClampMax = "64"))
	int32 MaxSubstepsPerFrame = 16;

	/** 命中目标后的非伤害反应；窗口开始时会被冻结，运行中修改资产不会影响已发出的命中。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|HitReaction")
	FADTargetHitReactionSpec TargetReaction;

	/** 命中强度；窗口开始时冻结进来源上下文，驱动命中音与命中特效。飞雪攻击所用 Profile 不允许 None。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Hit|Impact")
	EADCombatImpactStrength ImpactStrength = EADCombatImpactStrength::None;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Hit", meta = (EditCondition = "Mode == EADHitDetectionMode::VolumeSet", EditConditionHides))
	TArray<FADHitVolumeDefinition> Volumes;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Hit|Projectile", meta = (EditCondition = "Mode == EADHitDetectionMode::WindowBoundProjectile", EditConditionHides))
	TSubclassOf<AADCombatProjectile> ProjectileClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Hit|Projectile", meta = (EditCondition = "Mode == EADHitDetectionMode::WindowBoundProjectile", EditConditionHides))
	FName ProjectileSpawnAnchorName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Hit|Projectile", meta = (EditCondition = "Mode == EADHitDetectionMode::WindowBoundProjectile", EditConditionHides))
	FTransform ProjectileSpawnOffset = FTransform::Identity;
};
