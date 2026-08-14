#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/EngineTypes.h"
#include "ADAerialCombatConfigData.generated.h"

/** 角色级空战位移参数；具体动作身份与取消关系仍属于 ActionData。 */
UCLASS(BlueprintType)
class ACTIONDEMO_API UADAerialCombatConfigData : public UDataAsset
{
	GENERATED_BODY()

public:
	/** 点按跳跃使用的固定离地点高度；Ability 根据当前重力换算初速度。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Combat|Aerial", meta = (ClampMin = "0.0"))
	float FixedJumpHeight = 180.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Combat|Aerial", meta = (ClampMin = "0.0"))
	float TargetGroundClearance = 250.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Combat|Aerial", meta = (ClampMin = "0.0"))
	float FloorProbeDistance = 1000.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Combat|Aerial", meta = (ClampMin = "0.0"))
	float LandingDetectionDistance = 12.0f;

	/** 循环下落攻击每秒至少下降的距离；只补足 Loop 根运动没有提供的 Z 位移。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Combat|Aerial|Landing Attack", meta = (ClampMin = "0.0", Units = "cm/s"))
	float ImmediateLoopMinimumDescentSpeed = 600.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Combat|Aerial", meta = (ClampMin = "0.0"))
	float LandingMontageBlendOutTime = 0.05f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Combat|Aerial")
	TEnumAsByte<ECollisionChannel> FloorTraceChannel = ECC_Visibility;
};
