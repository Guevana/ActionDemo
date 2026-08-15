#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_AttackBase.h"
#include "Components/Combat/ADAerialCombatTypes.h"
#include "ADGameplayAbility_AerialAttackBase.generated.h"

class UAbilityTask_WaitGameplayEvent;
class UADAerialCombatComponent;

/** 普通空攻的会话所有者；入口策略替代 ActionData 中的多模式设置。 */
UCLASS(Blueprintable, Abstract)
class ACTIONDEMO_API UADGameplayAbility_AerialAttackBase : public UADGameplayAbility_AttackBase
{
	GENERATED_BODY()

public:
	EADAerialEntryPolicy GetEntryPolicy() const { return EntryPolicy; }
	const FGameplayTag& GetComboFamilyTag() const { return ComboFamilyTag; }

protected:
	virtual bool CanActivateAttackSpecialization(const FGameplayAbilityActorInfo* ActorInfo) const override;
	virtual bool BeginAttackSpecialization() override;
	virtual void CleanupAttackSpecialization(bool bWasCancelled) override;
	virtual bool RequiresStartedAttackMontage() const override { return true; }

	virtual bool ShouldWaitForAerialDescentEvent() const { return true; }
	virtual bool BeginDescentFromAerialNotify(UADAerialCombatComponent* AerialComponent);
	virtual void HandleAerialLanded(int32 AirborneCycleSerial, int32 ActionSerial);

	bool IsAerialCallbackCurrent(int32 AirborneCycleSerial, int32 ActionSerial) const;
	UADAerialCombatComponent* GetAerialCombatComponent() const;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Attack|Aerial")
	EADAerialEntryPolicy EntryPolicy = EADAerialEntryPolicy::StartOnly;

	/** 同一离地周期内只能续接完全相同的连段族。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Attack|Aerial")
	FGameplayTag ComboFamilyTag;

	int32 RegisteredAerialCycleSerial = INDEX_NONE;
	EADAerialResolvedEntry ResolvedAerialEntry = EADAerialResolvedEntry::Denied;

private:
	bool StartAerialDescentEventTask();

	UFUNCTION()
	void HandleAerialDescentEvent(FGameplayEventData Payload);

	UPROPERTY()
	TObjectPtr<UAbilityTask_WaitGameplayEvent> AerialDescentEventTask;
};
