#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "ADGameplayEffect_Sprint.generated.h"

/**
 * 疾跑加速 GE。
 * 无限时长、对 MoveSpeed 做加法修正；具体加速数值由 Ability 通过
 * Data.SprintSpeedBonus SetByCaller 传入，移除本 GE 即回落到步行速度。
 */
UCLASS()
class ACTIONDEMO_API UADGameplayEffect_Sprint : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UADGameplayEffect_Sprint();
};
