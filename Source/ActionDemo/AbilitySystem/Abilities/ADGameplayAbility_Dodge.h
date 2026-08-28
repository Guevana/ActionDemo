#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbilityTypes.h"
#include "AbilitySystem/Abilities/ADGameplayAbility.h"
#include "ADGameplayAbility_Dodge.generated.h"

class UAbilityTask_PlayMontageAndWait;
class UAbilityTask_WaitDelay;
class UAbilityTask_WaitGameplayEvent;
class UAnimMontage;
class ACharacter;

/** 闪避使用的四类动画。前/后由激活瞬间的移动输入决定，普通/完美由可扩展判定决定。 */
UENUM(BlueprintType)
enum class EADDodgeMontageType : uint8
{
	NormalForward,
	NormalBackward,
	PerfectForward,
	PerfectBackward
};

/**
 * 闪避 Ability。
 * C++ 负责方向选择、防御窗口、Montage 与完成通知生命周期；具体动画资产由派生 GA 配置。
 */
UCLASS(Blueprintable)
class ACTIONDEMO_API UADGameplayAbility_Dodge : public UADGameplayAbility
{
	GENERATED_BODY()

public:
	UADGameplayAbility_Dodge();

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

	/** 将“有无移动输入 × 是否完美闪避”稳定映射到四类 Montage，供运行时与自动化测试共用。 */
	UFUNCTION(BlueprintPure, Category = "ActionDemo|Dodge")
	static EADDodgeMontageType ResolveDodgeMontageType(bool bHasMovementInput, bool bPerfectDodge);

	/**
	 * 解析激活时的移动方向。Pending 输入可能在 Ability 回调前被 CharacterMovement 消费，
	 * 因此仅在 Pending 为空时回退到上一移动更新实际消费的输入方向。
	 */
	static FVector ResolveDodgeInputDirection(const FVector& PendingMovementInput, const FVector& LastMovementInput);

	/** 校验伤害前完美闪避事件是否属于当前 Avatar 与仍有效的判定窗口。 */
	static bool IsValidPerfectDodgeEvent(
		const FGameplayEventData& EventData,
		const AActor* ExpectedAvatar,
		bool bPerfectWindowActive);

	const UAnimMontage* GetNormalForwardDodgeMontage() const { return NormalForwardDodgeMontage; }
	const UAnimMontage* GetNormalBackwardDodgeMontage() const { return NormalBackwardDodgeMontage; }
	const UAnimMontage* GetPerfectForwardDodgeMontage() const { return PerfectForwardDodgeMontage; }
	const UAnimMontage* GetPerfectBackwardDodgeMontage() const { return PerfectBackwardDodgeMontage; }

protected:
	/** 前向普通闪避。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Dodge|Animation")
	TObjectPtr<UAnimMontage> NormalForwardDodgeMontage;

	/** 无移动输入时的后向普通闪避。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Dodge|Animation")
	TObjectPtr<UAnimMontage> NormalBackwardDodgeMontage;

	/** 前向完美闪避，当前默认判定不会选择该动画。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Dodge|Animation")
	TObjectPtr<UAnimMontage> PerfectForwardDodgeMontage;

	/** 后向完美闪避，当前默认判定不会选择该动画。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Dodge|Animation")
	TObjectPtr<UAnimMontage> PerfectBackwardDodgeMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Dodge|Animation", meta = (ClampMin = "0.0"))
	float DodgeMontageRate = 1.0f;

	/** DodgeFinished 后因移动输入退出站定段时的淡出时间。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Dodge|Animation", meta = (ClampMin = "0.0"))
	float MovementExitMontageBlendOutTime = 0.08f;

	/** Ability 被外部取消时的 Montage 淡出时间。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Dodge|Animation", meta = (ClampMin = "0.0"))
	float CancelMontageBlendOutTime = 0.08f;

	/** 闪避无敌窗口持续时间。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Dodge|Defense", meta = (ClampMin = "0.0"))
	float InvincibleDuration = 0.35f;

	/** 可触发完美闪避事件的判定窗口持续时间。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Dodge|Defense", meta = (ClampMin = "0.0"))
	float PerfectDodgeDuration = 0.16f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "ActionDemo|Dodge|Direction")
	bool bHasDodgeInputDirection = false;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "ActionDemo|Dodge|Direction")
	FVector DodgeInputWorldDirection = FVector::ZeroVector;

	/** X=Forward，Y=Right。 */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "ActionDemo|Dodge|Direction")
	FVector DodgeInputLocalDirection = FVector::ZeroVector;

	/** X=Right，Y=Forward，供方向 BlendSpace 使用。 */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "ActionDemo|Dodge|Direction")
	FVector2D DodgeBlendSpaceInput = FVector2D::ZeroVector;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "ActionDemo|Dodge|Animation")
	EADDodgeMontageType ActiveDodgeMontageType = EADDodgeMontageType::NormalBackward;

	/**
	 * 激活瞬间是否应直接选择完美闪避 Montage。
	 * 默认没有可靠威胁预测源，因此返回 false；未来由派生 GA 基于外部事实覆写。
	 */
	UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category = "ActionDemo|Dodge", meta = (DisplayName = "Should Use Perfect Dodge Montage"))
	bool ShouldUsePerfectDodgeMontage() const;
	virtual bool ShouldUsePerfectDodgeMontage_Implementation() const;

	UFUNCTION(BlueprintImplementableEvent, Category = "ActionDemo|Dodge", meta = (DisplayName = "On Dodge Finished"))
	void K2_OnDodgeFinished(bool bWasCancelled);

	UFUNCTION(BlueprintImplementableEvent, Category = "ActionDemo|Dodge", meta = (DisplayName = "On Perfect Dodge Triggered"))
	void K2_OnPerfectDodgeTriggered(const FGameplayEventData& EventData);

private:
	void ResetActivationState();
	void CleanupTasks();
	void BindMovementUpdates();
	void UnbindMovementUpdates();
	void CaptureDodgeInputDirection(const FGameplayAbilityActorInfo* ActorInfo);
	bool HasCurrentMovementInput() const;
	UAnimMontage* ResolveConfiguredMontage(EADDodgeMontageType MontageType) const;
	UAbilityTask_PlayMontageAndWait* CreateDodgeMontageTask(UAnimMontage* Montage);
	bool TryPromoteToPerfectDodgeMontage();
	void StartDodgeFinishedEventTask();
	void StartPerfectDodgeEventTask();
	void BeginDodgeWindows(const FGameplayAbilityActorInfo* ActorInfo);
	void RemoveDodgeWindowTag(const FGameplayTag& WindowTag, bool& bTagAddedFlag);
	void RemoveInvincibleTag();
	void RemovePerfectDodgeTag();
	void StopActiveDodgeMontage(float BlendOutTime) const;
	void FinishForMovementInput();

	UFUNCTION()
	void HandleDodgeFinishedEvent(FGameplayEventData Payload);

	UFUNCTION()
	void HandlePerfectDodgeEvent(FGameplayEventData Payload);

	UFUNCTION()
	void HandleInvincibleWindowFinished();

	UFUNCTION()
	void HandlePerfectDodgeWindowFinished();

	UFUNCTION()
	void HandleDodgeMontageCompleted();

	UFUNCTION()
	void HandleDodgeMontageAborted();

	UFUNCTION()
	void HandleMovementUpdated(float DeltaSeconds, FVector OldLocation, FVector OldVelocity);

	bool bInvincibleTagAdded = false;
	bool bPerfectDodgeTagAdded = false;
	bool bPerfectDodgeTriggered = false;
	bool bDodgeFinishedReceived = false;
	bool bIgnoreMontageAbort = false;

	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> ActiveDodgeMontage;

	UPROPERTY()
	TObjectPtr<UAbilityTask_PlayMontageAndWait> DodgeMontageTask;

	UPROPERTY()
	TObjectPtr<UAbilityTask_WaitGameplayEvent> DodgeFinishedEventTask;

	UPROPERTY()
	TObjectPtr<UAbilityTask_WaitGameplayEvent> PerfectDodgeEventTask;

	UPROPERTY()
	TObjectPtr<UAbilityTask_WaitDelay> InvincibleDelayTask;

	UPROPERTY()
	TObjectPtr<UAbilityTask_WaitDelay> PerfectDodgeDelayTask;

	UPROPERTY(Transient)
	TObjectPtr<ACharacter> BoundMovementCharacter;
};
