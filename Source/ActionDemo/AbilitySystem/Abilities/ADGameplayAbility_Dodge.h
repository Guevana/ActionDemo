#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/ADGameplayAbility.h"
#include "Abilities/GameplayAbilityTypes.h"
#include "ADGameplayAbility_Dodge.generated.h"

class UAbilityTask_PlayMontageAndWait;
class UAbilityTask_WaitDelay;
class UAbilityTask_WaitGameplayEvent;

/**
 * 标准闪避 Ability。
 * C++ 只负责无敌/极限闪避窗口和成功事件，位移与表现交给蓝图或资产。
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

protected:
	/** 闪避无敌窗口持续时间。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Dodge", meta = (ClampMin = "0.0"))
	float InvincibleDuration = 0.35f;

	/** 可触发极限闪避的窗口持续时间。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Dodge", meta = (ClampMin = "0.0"))
	float PerfectDodgeDuration = 0.16f;

	/** 闪避动画资产。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Dodge")
	TObjectPtr<UAnimMontage> DodgeAnimMontage;

	/** 本次闪避是否捕获到当前移动输入方向。 */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "ActionDemo|Dodge|Direction")
	bool bHasDodgeInputDirection = false;

	/** 本次闪避捕获到的世界空间移动输入方向。 */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "ActionDemo|Dodge|Direction")
	FVector DodgeInputWorldDirection = FVector::ZeroVector;

	/** 本次闪避捕获到的角色本地空间移动输入方向。X=Forward，Y=Right。 */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "ActionDemo|Dodge|Direction")
	FVector DodgeInputLocalDirection = FVector::ZeroVector;

	/** 供方向 BlendSpace 使用的二维输入。X=Right，Y=Forward。 */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "ActionDemo|Dodge|Direction")
	FVector2D DodgeBlendSpaceInput = FVector2D::ZeroVector;

	void CaptureDodgeInputDirection(const FGameplayAbilityActorInfo* ActorInfo);
	void BeginDodgeWindows(const FGameplayAbilityActorInfo* ActorInfo);
	/** 按“是否已添加”闩锁移除窗口 Loose Tag 的共用实现。 */
	void RemoveDodgeWindowTag(const FGameplayTag& WindowTag, bool& bTagAddedFlag);
	void RemoveInvincibleTag();
	void RemovePerfectDodgeTag();
	void TryFinishDodge();

	UFUNCTION()
	void HandleInvincibleWindowFinished();

	UFUNCTION()
	void HandlePerfectDodgeWindowFinished();

	UFUNCTION()
	void HandlePerfectDodgeEvent(FGameplayEventData Payload);

	/** 播放闪避 Montage；方向数据已由成员变量暴露给蓝图/动画层，这里不再重复传参。 */
	bool PlayDodgeMontage();

	UFUNCTION(BlueprintImplementableEvent, Category = "ActionDemo|Dodge", meta = (DisplayName = "On Dodge Finished"))
	void K2_OnDodgeFinished(bool bWasCancelled);

	UFUNCTION(BlueprintImplementableEvent, Category = "ActionDemo|Dodge", meta = (DisplayName = "On Perfect Dodge Triggered"))
	void K2_OnPerfectDodgeTriggered(const FGameplayEventData& EventData);

	bool bInvincibleTagAdded = false;
	bool bPerfectDodgeTagAdded = false;
	bool bPerfectDodgeTriggered = false;

	UPROPERTY()
	TObjectPtr<UAbilityTask_WaitDelay> InvincibleDelayTask;

	UPROPERTY()
	TObjectPtr<UAbilityTask_WaitDelay> PerfectDodgeDelayTask;

	UPROPERTY()
	TObjectPtr<UAbilityTask_WaitGameplayEvent> PerfectDodgeEventTask;

	UPROPERTY()
	TObjectPtr<UAbilityTask_PlayMontageAndWait> DodgeMontageTask;
};
