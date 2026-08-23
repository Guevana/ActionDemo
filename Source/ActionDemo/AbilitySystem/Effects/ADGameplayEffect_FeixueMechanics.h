#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "ADGameplayEffect_FeixueMechanics.generated.h"

/** CommonAttack_3 成功完成时获得 100 心念。 */
UCLASS()
class ACTIONDEMO_API UADGameplayEffect_FeixueMindGain100 : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UADGameplayEffect_FeixueMindGain100();
};

/** CommonAttack_4 Commit 时消耗 300 心念。 */
UCLASS()
class ACTIONDEMO_API UADGameplayEffect_FeixueMindCost300 : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UADGameplayEffect_FeixueMindCost300();
};

UCLASS()
class ACTIONDEMO_API UADGameplayEffect_FeixueChillGain10 : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UADGameplayEffect_FeixueChillGain10();
};

UCLASS()
class ACTIONDEMO_API UADGameplayEffect_FeixueChillGain50 : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UADGameplayEffect_FeixueChillGain50();
};

UCLASS()
class ACTIONDEMO_API UADGameplayEffect_FeixueChillGain100 : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UADGameplayEffect_FeixueChillGain100();
};

UCLASS()
class ACTIONDEMO_API UADGameplayEffect_FeixueChillCost100 : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UADGameplayEffect_FeixueChillCost100();
};

UCLASS()
class ACTIONDEMO_API UADGameplayEffect_FeixuePreHeavyPowerGain3 : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UADGameplayEffect_FeixuePreHeavyPowerGain3();
};

UCLASS()
class ACTIONDEMO_API UADGameplayEffect_FeixuePreHeavyPowerCost1 : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UADGameplayEffect_FeixuePreHeavyPowerCost1();
};

UCLASS()
class ACTIONDEMO_API UADGameplayEffect_FeixueHeavyPowerGain1 : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UADGameplayEffect_FeixueHeavyPowerGain1();
};

UCLASS()
class ACTIONDEMO_API UADGameplayEffect_FeixueHeavyPowerCost3 : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UADGameplayEffect_FeixueHeavyPowerCost3();
};

/** CommonSkill 成功完成后开启的一次性 CommonAttack_3 额外心念窗口。 */
UCLASS()
class ACTIONDEMO_API UADGameplayEffect_FeixueCommonAttack3BonusWindow : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UADGameplayEffect_FeixueCommonAttack3BonusWindow();
	virtual void PostInitProperties() override;
};

/** CommonAttack_4 成功完成后开启的一次性共鸣解放窗口。 */
UCLASS()
class ACTIONDEMO_API UADGameplayEffect_FeixueLiberationReady : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UADGameplayEffect_FeixueLiberationReady();
	virtual void PostInitProperties() override;
};
