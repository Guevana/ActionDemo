#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Components/Combat/ADCombatHitTypes.h"
#include "ADCombatHitReceiverInterface.generated.h"

UINTERFACE(BlueprintType)
class ACTIONDEMO_API UADCombatHitReceiverInterface : public UInterface
{
	GENERATED_BODY()
};

/**
 * 可接收已结算命中事实的目标接口。
 * GAS GameplayEvent 是伤害入口；只有实际应用且非致死的结果会进入本接口。
 */
class ACTIONDEMO_API IADCombatHitReceiverInterface
{
	GENERATED_BODY()

public:
	/** 仅在伤害确实应用且非致死时调用，供目标侧反应系统消费。 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "ActionDemo|Hit")
	void ReceiveResolvedCombatHit(const FADResolvedCombatHit& ResolvedHit);
};
