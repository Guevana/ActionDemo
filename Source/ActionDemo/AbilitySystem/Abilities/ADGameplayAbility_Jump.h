#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/ADGameplayAbility.h"
#include "ADGameplayAbility_Jump.generated.h"

class UAbilityTask_PlayMontageAndWait;
class UAnimMontage;

UENUM(BlueprintType)
enum class EADJumpMontageType : uint8
{
	Standing,
	Forward
};

/** 固定高度点按跳跃；按激活瞬间有无移动输入选择原地/前跳 Montage，不占用 Combat 动作所有权。 */
UCLASS(Blueprintable)
class ACTIONDEMO_API UADGameplayAbility_Jump : public UADGameplayAbility
{
	GENERATED_BODY()

public:
	UADGameplayAbility_Jump();

	virtual bool CanActivateAbility(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags = nullptr,
		const FGameplayTagContainer* TargetTags = nullptr,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

	virtual void ActivateAbility(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		bool bReplicateEndAbility,
		bool bWasCancelled) override;

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Jump")
	static EADJumpMontageType ResolveJumpMontageType(bool bHasMovementInput);

	/** Pending 已被移动组件消费时依次回退 LastInput 与当前加速度。 */
	static FVector ResolveJumpInputDirection(
		const FVector& PendingMovementInput,
		const FVector& LastMovementInput,
		const FVector& CurrentAcceleration,
		float MinimumInputMagnitude = 0.1f);

	UAnimMontage* GetStandingJumpMontage() const { return StandingJumpMontage.Get(); }
	UAnimMontage* GetForwardJumpMontage() const { return ForwardJumpMontage.Get(); }
	float GetJumpHeight() const { return JumpHeight; }

protected:
	/** 点按跳跃的设计高度；专属于 Jump Ability，不再通过角色级空战配置间接注入。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Jump", meta = (ClampMin = "0.0", Units = "cm"))
	float JumpHeight = 180.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Jump|Animation")
	TObjectPtr<UAnimMontage> StandingJumpMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Jump|Animation")
	TObjectPtr<UAnimMontage> ForwardJumpMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Jump|Animation", meta = (ClampMin = "0.01"))
	float JumpMontageRate = 1.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Jump|Animation", meta = (ClampMin = "0.0"))
	float CancelMontageBlendOutTime = 0.08f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Jump|Input", meta = (ClampMin = "0.0"))
	float MovementInputThreshold = 0.1f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "ActionDemo|Jump|Animation")
	EADJumpMontageType ActiveJumpMontageType = EADJumpMontageType::Standing;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "ActionDemo|Jump|Input")
	FVector JumpInputWorldDirection = FVector::ZeroVector;

private:
	void ResetActivationState();
	void CleanupMontageTask();
	UAnimMontage* ResolveConfiguredMontage(EADJumpMontageType MontageType) const;
	bool CreateJumpMontageTask(UAnimMontage* Montage);
	void StopActiveJumpMontage(float BlendOutTime) const;

	UFUNCTION()
	void HandleJumpMontageCompleted();

	UFUNCTION()
	void HandleJumpMontageAborted();

	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> ActiveJumpMontage;

	UPROPERTY()
	TObjectPtr<UAbilityTask_PlayMontageAndWait> JumpMontageTask;

	bool bIgnoreMontageAbort = false;
};
