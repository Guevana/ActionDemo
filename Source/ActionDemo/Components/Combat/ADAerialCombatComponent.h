#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Components/Combat/ADAerialCombatTypes.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ADAerialCombatComponent.generated.h"

class AADCharacterBase;

DECLARE_MULTICAST_DELEGATE_TwoParams(FADAerialLandedNativeSignature, int32 /*CycleSerial*/, int32 /*ActionSerial*/);

/** 空战周期、动作 Serial、Flying 根运动控制和碰撞落地的唯一事实所有者。 */
UCLASS(ClassGroup=(ActionDemo), BlueprintType, meta=(BlueprintSpawnableComponent))
class ACTIONDEMO_API UADAerialCombatComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UADAerialCombatComponent();

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Combat|Aerial")
	FADAerialCombatSnapshot GetSnapshot() const { return StateMachine.GetSnapshot(); }

	EADAerialResolvedEntry ResolveAerialEntry(EADAerialEntryPolicy EntryPolicy, const FGameplayTag& ComboFamilyTag) const;

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Combat|Aerial")
	bool CanStartAerialCombo() const { return StateMachine.CanStartAction(); }

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Combat|Aerial")
	bool CanContinueAerialCombo(const FGameplayTag& ComboFamilyTag) const { return StateMachine.CanContinueAction(ComboFamilyTag); }

	/** Jump 等明确入口开启一次离地机会；普通走下悬崖不会自动获得空连。 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Combat|Aerial")
	int32 OpenAirborneOpportunity();

	bool BeginAerialAction(EADAerialResolvedEntry ResolvedEntry, const FGameplayTag& ComboFamilyTag, int32 ActionSerial);
	bool PrepareAerialHandoff(int32 OutgoingActionSerial, const FGameplayTag& IncomingFamilyTag);
	bool BeginRootMotionDescent(int32 AirborneCycleSerial, int32 ActionSerial);
	bool BeginLandingAttackWindup(int32 AirborneCycleSerial, int32 ActionSerial);
	bool BeginGravityDescent(int32 AirborneCycleSerial, int32 ActionSerial);
	bool EndAerialAction(int32 ActionSerial);
	bool AbortAerialHandoff(int32 OutgoingActionSerial);

	/** 后续技能可显式刷新本次离地的空连机会；调用会递增 Cycle Serial 以隔离迟到回调。 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Combat|Aerial")
	int32 ResetAerialComboUsage(FGameplayTag ReasonTag);

	void HandleMovementModeChanged(EMovementMode PreviousMode, uint8 PreviousCustomMode);
	void ResetAerialCombatState(bool bRestoreMovement = false);

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Combat|Aerial")
	bool IsAerialCombatActive() const { return StateMachine.GetSnapshot().IsAerialMovementActive(); }

	FADAerialLandedNativeSignature OnAerialLanded;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void CacheOwnerReferences();
	void SetAerialMovementMode();
	void RestoreFallingMovementMode();
	bool IsCloseEnoughToLand() const;

	FADAerialCombatStateMachine StateMachine;

	UPROPERTY(Transient)
	TObjectPtr<AADCharacterBase> OwnerCharacter;

	UPROPERTY(Transient)
	TObjectPtr<UCharacterMovementComponent> MovementComponent;

	bool bChangingMovementModeInternally = false;
	bool bUseRootMotionLandingDetection = false;
};
