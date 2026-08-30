#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ADEnemyHitReactionConfigData.generated.h"

class UAnimMontage;

/** 敌人受击节奏与两套 Montage 协议；不保存运行时状态。 */
UCLASS(BlueprintType)
class ACTIONDEMO_API UADEnemyHitReactionConfigData : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Animation")
	TObjectPtr<UAnimMontage> AirReactionMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Animation")
	TObjectPtr<UAnimMontage> GroundReactionMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Air", meta = (ClampMin = "0.0"))
	float AirLaunchRiseDuration = 0.25f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Air", meta = (ClampMin = "0.0"))
	float AirHitHoldDuration = 0.35f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Air", meta = (ClampMin = "0.0"))
	float AirLandedGetUpDelay = 1.2f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Ground", meta = (ClampMin = "1"))
	int32 GroundHitsToKnockDown = 3;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Ground", meta = (ClampMin = "0.0"))
	float GroundHitCountWindow = 1.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Ground", meta = (ClampMin = "0.0"))
	float GroundDownDuration = 1.2f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Animation|Air Sections")
	FName AirHitSection = TEXT("AirHit");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Animation|Air Sections")
	FName AirHoldSection = TEXT("AirHold");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Animation|Air Sections")
	FName AirGetUpSection = TEXT("GetUp");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Animation|Ground Sections")
	FName GroundHitSection = TEXT("GroundHit");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Animation|Ground Sections")
	FName LandingDownSection = TEXT("LandingDown");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Animation|Ground Sections")
	FName DownHoldSection = TEXT("DownHold");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Animation|Ground Sections")
	FName GroundGetUpSection = TEXT("GetUp");
};
