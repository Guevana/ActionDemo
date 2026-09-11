#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "ADEnemyConfigData.generated.h"

USTRUCT(BlueprintType)
struct ACTIONDEMO_API FADEnemyAttackOption
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FGameplayTag ActionTag;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float MinDistance = 100.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float MaxDistance = 260.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Weight = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Cooldown = 3.f;
};

/**
 * 敌人首版通用配置。
 * 蓝图敌人通过该资产配置基础 AI 感知和战斗距离。
 */
UCLASS(BlueprintType)
class ACTIONDEMO_API UADEnemyConfigData : public UDataAsset
{
	GENERATED_BODY()

public:
	/** 空列表保持 CommonMelee 原有行为；强敌通过独立配置启用战术链路。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="ActionDemo|Tactics") TArray<FADEnemyAttackOption> Attacks;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="ActionDemo|Tactics") float TargetMemoryDuration = 1.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="ActionDemo|Tactics") float MaxAttackHeightDifference = 120.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="ActionDemo|Tactics") float CloseDistance = 100.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="ActionDemo|Tactics") float ObserveMinDistance = 280.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="ActionDemo|Tactics") float ObserveMaxDistance = 360.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="ActionDemo|Tactics") float ApproachDistance = 200.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="ActionDemo|Tactics") float WalkSpeed = 220.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="ActionDemo|Tactics") float ChaseSpeed = 450.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="ActionDemo|Tactics") float TurnSpeed = 360.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="ActionDemo|Tactics") float FacingTolerance = 15.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="ActionDemo|Tactics") float MoveRetryDelay = 0.5f;
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|AI", meta = (ClampMin = "0.0"))
	float AttackRange = 220.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|AI", meta = (ClampMin = "0.0"))
	float LoseTargetDistance = 2400.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Perception", meta = (ClampMin = "0.0"))
	float SightRadius = 1800.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Perception", meta = (ClampMin = "0.0"))
	float LoseSightRadius = 2200.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Perception", meta = (ClampMin = "0.0", ClampMax = "180.0"))
	float PeripheralVisionAngleDegrees = 75.0f;
};
