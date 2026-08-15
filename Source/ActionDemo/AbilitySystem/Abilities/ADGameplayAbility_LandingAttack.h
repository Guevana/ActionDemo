#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_AerialAttackBase.h"
#include "ADGameplayAbility_LandingAttack.generated.h"

/** 固定 Start→Loop→End 协议的重力下落攻击。 */
UCLASS(Blueprintable)
class ACTIONDEMO_API UADGameplayAbility_LandingAttack : public UADGameplayAbility_AerialAttackBase
{
	GENERATED_BODY()

public:
	const FName& GetStartSectionName() const { return StartSectionName; }
	const FName& GetLoopSectionName() const { return LoopSectionName; }
	const FName& GetEndSectionName() const { return EndSectionName; }

protected:
	virtual FName ResolveAttackMontageStartSection() const override;
	virtual bool HandleAttackMontageStarted() override;
	virtual bool CanConsumeAttackFinishedEvent(const FGameplayEventData& Payload) const override;
	virtual void CleanupAttackSpecialization(bool bWasCancelled) override;
	virtual bool BeginDescentFromAerialNotify(UADAerialCombatComponent* AerialComponent) override;
	virtual void HandleAerialLanded(int32 AirborneCycleSerial, int32 ActionSerial) override;

private:
	bool HasValidLandingMontageTopology() const;
	bool ReassertLandingStartSection();
	bool TryEnterEndSection();

	/** 下落攻击三阶段的资产契约。名称属于具体 Ability 资产，不能依赖静默硬编码。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Attack|Landing", meta = (AllowPrivateAccess = "true"))
	FName StartSectionName = TEXT("Start");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Attack|Landing", meta = (AllowPrivateAccess = "true"))
	FName LoopSectionName = TEXT("Loop");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Attack|Landing", meta = (AllowPrivateAccess = "true"))
	FName EndSectionName = TEXT("End");

	bool bLandingSectionStarted = false;
};
