#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Core/CameraRigInstanceID.h"
#include "ADLockOnControlComponent.generated.h"

class AADCharacterBase;
class UADTargetingComponent;
class UCameraRigAsset;
class UVector3dCameraVariable;

/**
 * Consumes TargetingComponent target facts and drives lock-on character control.
 * This component owns presentation/control behavior only; target selection stays in TargetingComponent.
 */
UCLASS(ClassGroup=(ActionDemo), BlueprintType, Blueprintable, meta=(BlueprintSpawnableComponent))
class ACTIONDEMO_API UADLockOnControlComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UADLockOnControlComponent();

	/** Whether locked characters should rotate toward CurrentTarget. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|LockOn")
	bool bFaceTargetWhileLocked = true;

	/** Whether lock-on temporarily overrides CharacterMovement rotation settings. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|LockOn")
	bool bOverrideMovementRotation = true;

	/** Actor yaw interpolation speed while facing the locked target. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|LockOn", meta = (ClampMin = "0.0"))
	float RotationInterpSpeed = 12.0f;

	/** Skip facing updates when owner and target are too close on the horizontal plane. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|LockOn", meta = (ClampMin = "0.0"))
	float MinRotationDistance = 50.0f;

	/** Whether lock-on should switch the owning player controller into lock-on movement mode. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|LockOn|Movement")
	bool bUpdateControllerMovementModeWhileLocked = true;

	/** Distance used by the controller to remove the camera-relative movement component toward the target. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|LockOn|Movement", meta = (ClampMin = "0.0"))
	float LockOnMoveMinTargetDistance = 80.0f;

	/** Compatibility name: whether close-range camera-relative input may still contain a component toward the target. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|LockOn|Movement")
	bool bAllowLockOnForwardMoveAtCloseRange = false;

	/** 锁敌安全区构图 Rig；作为全局 Modifier，OrderKey 低于动作镜头。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|LockOn|Camera")
	TObjectPtr<UCameraRigAsset> LockOnFramingCameraRig;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|LockOn|Camera")
	int32 LockOnCameraOrderKey = -100;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UFUNCTION()
	void HandleTargetChanged(AActor* OldTarget, AActor* NewTarget);

	void StartLockControl();
	void StopLockControl(bool bRestoreMovementSettings = true);
	void CacheMovementRotationSettings();
	void ApplyLockMovementRotationSettings(bool bOrientToMovement) const;
	void RestoreMovementRotationSettings();
	bool IsOwnerSprinting() const;
	bool IsOwnerMontagePlaying() const;
	void UpdateFacingRotation(float DeltaTime, const AActor* CurrentTarget) const;
	void StartLockOnFramingRig();
	void StopLockOnFramingRig();
	void UpdateLockOnTargetLocation(const AActor* CurrentTarget) const;
	UCameraRigAsset* ResolveLockOnFramingRig();
	UVector3dCameraVariable* ResolveLockOnTargetLocationVariable() const;
	void ApplyControllerMovementMode(AActor* CurrentTarget) const;
	void ClearControllerMovementMode() const;
	bool IsValidLockTarget(const AActor* Target) const;

	UPROPERTY(Transient)
	TObjectPtr<AADCharacterBase> OwnerCharacter;

	UPROPERTY(Transient)
	TObjectPtr<UADTargetingComponent> TargetingComponent;

	bool bLockControlActive = false;
	bool bHasCachedMovementRotationSettings = false;
	bool bCachedOrientRotationToMovement = false;
	bool bCachedUseControllerDesiredRotation = false;

	/** 锁敌期间运行的安全区构图 Global Modifier Rig 实例句柄。 */
	FCameraRigInstanceID ActiveLockOnFramingRigID;

	/** 资产尚未接线时的安全回退：仍使用相同节点与默认构图参数，避免锁敌退化回 AimAtActor。 */
	UPROPERTY(Transient)
	TObjectPtr<UCameraRigAsset> RuntimeLockOnFramingRig;

	UPROPERTY(Transient)
	TObjectPtr<UVector3dCameraVariable> RuntimeLockOnTargetLocationVariable;
};
