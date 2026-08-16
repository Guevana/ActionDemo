#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "ADGameplayEffect_CombatStyle.generated.h"

/**
 * 常规形态 GE：无限时长，授予 State.Combat.CommonStyle。
 * 应用后角色 ASC 持续持有该标签，直到形态切换攻击移除本 GE。
 */
UCLASS()
class ACTIONDEMO_API UADGameplayEffect_CommonStyle : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UADGameplayEffect_CommonStyle();

	virtual void PostInitProperties() override;
};

/**
 * 爆发形态 GE：无限时长，授予 State.Combat.BurstStyle。
 * 应用后角色 ASC 持续持有该标签，直到形态切换攻击移除本 GE。
 */
UCLASS()
class ACTIONDEMO_API UADGameplayEffect_BurstStyle : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UADGameplayEffect_BurstStyle();

	virtual void PostInitProperties() override;
};
