#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Character/Enemy/ADEnemyHitReactionTypes.h"
#include "Components/Combat/ADCombatHitTypes.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ADEnemyHitReactionComponent.generated.h"

class AADEnemyCharacter;
class UADEnemyHitReactionConfigData;
class UAnimMontage;

/**
 * 敌人受击事实收件箱。它不推进任何反应阶段；只有 StateTree Task 能 Claim 请求并写 ActivePhase。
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
	FADEnemyHitReactionSnapshot GetReactionSnapshot() const;

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Enemy|HitReaction")
	bool IsActionFrozen() const { return bActionFrozen; }

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Enemy|HitReaction")
	UADEnemyHitReactionConfigData* GetReactionConfig() const { return ReactionConfig; }

	/** 以下接口是 StateTree 受击任务的写边界。 */
	bool ClaimPendingRequest(EADEnemyHitReactionRequestType ExpectedType, int32& OutReactionSerial);
	bool EnterPhase(EADEnemyHitReactionPhase NewPhase, int32 ReactionSerial);
	bool ClearPhase(int32 ReactionSerial);
	bool BeginReactionMontageSection(FName SectionName, int32 ReactionSerial, bool bForceNewInstance);
	void StopReactionMontageSession(float BlendOutTime);
	bool HasReactionMontageSectionReachedEnd(FName SectionName, int32 ReactionSerial) const;
	FName GetSectionForPhase(EADEnemyHitReactionPhase Phase) const;
	void ApplyActiveLaunch();
	void HoldInAir();
	void RestoreFalling();
	void StopCombatAndMovement();

	bool RegisterExpectedAnimationSignal(
		FName ExpectedSection,
		int32 ReactionSerial,
		EADEnemyHitReactionAnimationSignal ExpectedSignal);
	void HandleAnimationSignal(
		EADEnemyHitReactionAnimationSignal Signal,
		UAnimMontage* SourceMontage,
		int32 MontageInstanceId);
	bool HasMatchingAnimationSignal(int32 ReactionSerial, EADEnemyHitReactionAnimationSignal Signal) const;
	bool HasReachedFalling(int32 AirCycle) const;
	bool HasLanded(int32 AirCycle) const;
	void ClearAnimationExpectation(int32 ReactionSerial);

	static float ResolveExtendedFreezeRemaining(float CurrentRemaining, float RequestedDuration)
	{
		return FMath::Max(FMath::Max(0.0f, CurrentRemaining), FMath::Max(0.0f, RequestedDuration));
	}

	void Configure(UADEnemyHitReactionConfigData* InConfig);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION()
	void HandleOwnerLanded(const FHitResult& Hit);

private:
	const UADEnemyHitReactionConfigData* ResolveConfig() const;
	AADEnemyCharacter* GetEnemyOwner() const;
	void PublishRequest(EADEnemyHitReactionRequestType RequestType, const FADResolvedCombatHit& ResolvedHit);
	void ExpireGroundHitCountIfNeeded();
	void UpdateHitReactTag();
	void UpdateTickEnabled();
	void EndActionFreeze(bool bRestoreState);
	static bool IsDownedFamily(EADEnemyHitReactionPhase Phase);

	UPROPERTY(Transient)
	TObjectPtr<UADEnemyHitReactionConfigData> ReactionConfig;

	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> ExpectedMontage;

	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> ActiveReactionMontage;

	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> PausedMontage;

	FADEnemyHitReactionSnapshot Snapshot;
	int32 NextRequestSerial = 0;
	uint64 PendingPublishedFrame = 0;
	double GroundHitCountExpiryTime = 0.0;
	FVector PendingLaunchWorldVelocity = FVector::ZeroVector;
	FVector ActiveLaunchWorldVelocity = FVector::ZeroVector;
	int32 FallingAirCycleSerial = 0;
	int32 LandedAirCycleSerial = 0;
	int32 AnimationSignalReactionSerial = 0;
	int32 ExpectedMontageInstanceId = INDEX_NONE;
	int32 ExpectedAnimationReactionSerial = 0;
	int32 ActiveReactionMontageInstanceId = INDEX_NONE;
	int32 ActiveReactionMontageSerial = 0;
	FName ActiveReactionSection = NAME_None;
	FName ExpectedAnimationSection = NAME_None;
	EADEnemyHitReactionAnimationSignal ExpectedAnimationSignal = EADEnemyHitReactionAnimationSignal::None;
	bool bHitReactTagApplied = false;

	bool bActionFrozen = false;
	float FreezeRemaining = 0.0f;
	TEnumAsByte<EMovementMode> SavedMovementMode = MOVE_None;
	uint8 SavedCustomMovementMode = 0;
	FVector SavedVelocity = FVector::ZeroVector;
	bool bStateTreeTickWasEnabled = false;
	bool bPathFollowingPaused = false;
};
