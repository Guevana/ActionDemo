#pragma once
#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_AttackBase.h"
#include "ADGameplayAbility_HoldParryAttack.generated.h"

UCLASS(Blueprintable)
class ACTIONDEMO_API UADGameplayAbility_HoldParryAttack : public UADGameplayAbility_AttackBase
{
	GENERATED_BODY()
public:
	UPROPERTY(EditDefaultsOnly, Category="ActionDemo|Hold") FName StartSection = TEXT("Start");
	UPROPERTY(EditDefaultsOnly, Category="ActionDemo|Hold") FName LoopSection = TEXT("Loop");
	UPROPERTY(EditDefaultsOnly, Category="ActionDemo|Hold") FName EndSection = TEXT("End");
protected:
	virtual bool CanActivateAttackSpecialization(const FGameplayAbilityActorInfo* ActorInfo) const override;
	virtual FName ResolveAttackMontageStartSection() const override { return StartSection; }
	virtual bool HandleAttackMontageStarted() override;
	virtual bool RequiresStartedAttackMontage() const override { return true; }
	virtual bool CanConsumeAttackFinishedEvent(const FGameplayEventData& Payload) const override;
	virtual void CleanupAttackSpecialization(bool bWasCancelled) override;
private:
	void HandleRelease(FGameplayTag Tag, uint64 Serial, bool bCancelled);
	uint64 PressSerial = 0;
	bool bReleased = false;
};
