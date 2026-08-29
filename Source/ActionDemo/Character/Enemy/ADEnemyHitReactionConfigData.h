#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ADEnemyHitReactionConfigData.generated.h"

class UAnimMontage;

/** CommonMelee 等敌人的受击节奏与表现配置；不保存任何运行时状态。 */
UCLASS(BlueprintType)
class ACTIONDEMO_API UADEnemyHitReactionConfigData : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Ground", meta = (ClampMin = "1"))
	int32 GroundHitsToKnockDown = 3;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Ground", meta = (ClampMin = "0.0"))
	float GroundHitCountWindow = 1.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Air", meta = (ClampMin = "0.0"))
	float AirSuspendDuration = 0.35f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Downed", meta = (ClampMin = "0.0"))
	float DownedDuration = 1.2f;

	/** 单一反应 Montage 是 CommonMelee 受击表现的唯一动画事实源。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Animation")
	TObjectPtr<UAnimMontage> ReactionMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Animation|Sections")
	FName GroundHitSection = TEXT("GroundHit");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Animation|Sections")
	FName AirHoldSection = TEXT("AirHold");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Animation|Sections")
	FName AirHitSection = TEXT("AirHit");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Animation|Sections")
	FName LandingDownSection = TEXT("LandingDown");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Animation|Sections")
	FName DownedHoldSection = TEXT("DownedHold");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Animation|Sections")
	FName DownedHitSection = TEXT("DownedHit");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Animation|Sections")
	FName GetUpSection = TEXT("GetUp");
};
