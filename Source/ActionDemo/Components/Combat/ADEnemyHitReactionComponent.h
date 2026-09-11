#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Character/Enemy/ADEnemyHitReactionTypes.h"
#include "Components/Combat/ADCombatHitTypes.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "AITypes.h"
#include "ADEnemyHitReactionComponent.generated.h"

class AADEnemyCharacter;
class UADEnemyHitReactionConfigData;
class UAnimMontage;

USTRUCT(BlueprintType)
struct FADEnemyArmorFeedbackSnapshot
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadOnly) int32 FeedbackSerial = 0;
	UPROPERTY(BlueprintReadOnly) float Time = .2f;
	UPROPERTY(BlueprintReadOnly) float Weight = 0.f;
};

/**
 * 敌人受击流程的唯一运行时所有者。
 * StateTree 只观察 Air/Ground 宏观模式；Montage、Section、计时与物理切换均在此推进。
 */
UCLASS(ClassGroup = (ActionDemo), meta = (BlueprintSpawnableComponent))
class ACTIONDEMO_API UADEnemyHitReactionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UADEnemyHitReactionComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Enemy|HitReaction")
	void ApplyResolvedHit(const FADResolvedCombatHit& ResolvedHit);

	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Enemy|HitReaction")
	void FreezeCurrentAction(float Duration);

	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Enemy|HitReaction")
	void ResetReactionState();

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Enemy|HitReaction")
	FADEnemyHitReactionSnapshot GetReactionSnapshot() const { return Snapshot; }

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Enemy|HitReaction")
	bool IsActionFrozen() const { return bActionFrozen; }

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Enemy|HitReaction")
	UADEnemyHitReactionConfigData* GetReactionConfig() const { return ReactionConfig; }

	static float ResolveExtendedFreezeRemaining(float CurrentRemaining, float RequestedDuration)
	{
		return FMath::Max(FMath::Max(0.0f, CurrentRemaining), FMath::Max(0.0f, RequestedDuration));
	}

	void Configure(UADEnemyHitReactionConfigData* InConfig);
	void BeginArmorWindow(UAnimSequenceBase* Animation, int32 NotifyInstanceId, int32 MontageInstanceId);
	void EndArmorWindow(UAnimSequenceBase* Animation, int32 NotifyInstanceId);
	void ClearArmorForAction(int32 Serial);
	void ReleaseForUnpossess();
	UFUNCTION(BlueprintPure, Category="ActionDemo|Enemy|Armor") bool HasAttackArmor() const;
	UFUNCTION(BlueprintPure, Category="ActionDemo|Enemy|Armor") float GetArmorHitTime() const { return ArmorHitTime; }
	UFUNCTION(BlueprintPure, Category="ActionDemo|Enemy|Armor") float GetArmorHitWeight() const;
	FADEnemyArmorFeedbackSnapshot GetArmorFeedbackSnapshot() const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION()
	void HandleOwnerLanded(const FHitResult& Hit);

private:
	struct FArmorWindow { int32 Serial = INDEX_NONE; TWeakObjectPtr<UAnimSequenceBase> Animation; };
	TMap<int32, FArmorWindow> ArmorWindows;
	float ArmorHitTime = 0.2f;
	int32 ArmorFeedbackSerial = 0;
	FAIRequestID FrozenMoveRequest;
	bool bMeshWasPaused = false;
	const UADEnemyHitReactionConfigData* ResolveConfig() const;
	AADEnemyCharacter* GetEnemyOwner() const;
	void StartGroundHit(bool bWillKnockDown);
	void StartAirHit(const FADResolvedCombatHit& ResolvedHit, bool bInitialLaunch);
	void EnterGroundLanding();
	void EnterGroundDown();
	void EnterGroundGetUp();
	void EnterAirSuspended();
	void EnterAirFalling();
	void EnterAirLanding();
	void EnterAirGroundedWait();
	void EnterAirGetUp();
	void CompleteReaction();
	void StopCombatAndMovement();

	bool PlayAirHitSection();
	bool PlayReactionSection(UAnimMontage* Montage, FName Section);
	bool EnsureReactionSection(UAnimMontage* Montage, FName Section);
	bool JumpReactionSection(FName Section);
	bool IsCurrentReactionSection(FName Section) const;
	bool HasActiveSectionReachedEnd(FName Section) const;
	bool IsMontageSessionValid() const;
	void StopReactionMontage(float BlendOutTime);
	void LogAnimationFailureOnce(const TCHAR* Reason, UAnimMontage* Montage, FName Section);

	void TickGroundReaction(float DeltaTime);
	void TickAirReaction(float DeltaTime);
	void TickGroundCountWindow(float DeltaTime);
	void UpdateHitReactTag();
	void UpdateTickEnabled();
	void EndActionFreeze(bool bRestoreState);
	void ResumeReactionChangedDuringFreeze();

	UPROPERTY(Transient)
	TObjectPtr<UADEnemyHitReactionConfigData> ReactionConfig;

	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> ActiveReactionMontage;

	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> PausedMontage;

	FADEnemyHitReactionSnapshot Snapshot;
	int32 NextReactionSerial = 0;
	int32 ActiveMontageInstanceId = INDEX_NONE;
	int32 ActiveMontageSerial = 0;
	FName ActiveSection = NAME_None;
	float StepRemaining = 0.0f;
	float GroundCountRemaining = 0.0f;
	bool bGroundHitWillKnockDown = false;
	bool bLoggedAnimationFailure = false;
	bool bHitReactTagApplied = false;

	bool bActionFrozen = false;
	float FreezeRemaining = 0.0f;
	TEnumAsByte<EMovementMode> SavedMovementMode = MOVE_None;
	uint8 SavedCustomMovementMode = 0;
	FVector SavedVelocity = FVector::ZeroVector;
	bool bStateTreeTickWasEnabled = false;
	bool bPathFollowingPaused = false;
	bool bReactionChangedDuringFreeze = false;
	FVector FrozenAirVelocity = FVector::ZeroVector;
};
