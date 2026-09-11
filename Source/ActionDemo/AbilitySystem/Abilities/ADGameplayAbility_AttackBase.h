#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/ADGameplayAbility.h"
#include "ADGameplayAbility_AttackBase.generated.h"

class UAbilityTask_PlayMontageAndWait;
class UAbilityTask_WaitGameplayEvent;
class UADCombatActionData;
class UAnimInstance;
class AADCharacterBase;
struct FADCombatHitEventData;

/** 攻击公共生命周期；空战入口和特殊动画编排由派生 Ability 负责。 */
UCLASS(Blueprintable, Abstract)
class ACTIONDEMO_API UADGameplayAbility_AttackBase : public UADGameplayAbility
{
	GENERATED_BODY()

public:
	UADGameplayAbility_AttackBase();

	/** 最近一次启动或运行时故障；由 StateTree 任务读取并写入 Rewind Debugger Trace。 */
	const FString& GetRuntimeDiagnostic() const { return RuntimeDiagnostic; }

	virtual bool CanActivateAbility(
		FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags = nullptr,
		const FGameplayTagContainer* TargetTags = nullptr,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

	virtual void ActivateAbility(
		FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		FGameplayAbilityActivationInfo ActivationInfo,
		const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(
		FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		FGameplayAbilityActivationInfo ActivationInfo,
		bool bReplicateEndAbility,
		bool bWasCancelled) override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Attack")
	TObjectPtr<UADCombatActionData> ActionData;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="ActionDemo|Defense")
	bool bParryOnStarted = false;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="ActionDemo|Defense", meta=(ClampMin="0.0", ClampMax="1.0"))
	float ParryPredictionHorizon = 0.15f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="ActionDemo|Defense", meta=(ClampMin="0.0"))
	float ParryFreezeDuration = 0.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="ActionDemo|Defense")
	FName ParrySuccessEventId = TEXT("Defense.Parry.Success");

	/** 当前动作实例首次确认命中敌人时执行；同一 Action Serial 只结算一次。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Ability|Mechanics")
	TArray<FADAbilitySuccessfulEndRule> SuccessfulHitRules;

protected:
	/** 派生 Ability 的无副作用激活预检。 */
	virtual bool CanActivateAttackSpecialization(const FGameplayAbilityActorInfo* ActorInfo) const;

	/** Combat Action Serial 登记完成后领取派生运行时上下文。 */
	virtual bool BeginAttackSpecialization();

	/** 派生 Ability 可选择固定 Montage 入口；普通攻击使用 Montage 默认入口。 */
	virtual FName ResolveAttackMontageStartSection() const;

	/** Montage Task 启动后执行派生编排；返回 false 会安全取消 Ability。 */
	virtual bool HandleAttackMontageStarted();
	virtual bool RequiresStartedAttackMontage() const;

	/** 来源 Montage 已匹配后，派生 Ability 可进一步限制完成通知的合法时机。 */
	virtual bool CanConsumeAttackFinishedEvent(const FGameplayEventData& Payload) const;

	/** Ability 结束时释放派生上下文。 */
	virtual void CleanupAttackSpecialization(bool bWasCancelled);

	bool ResolveAttackWarpTarget();
	bool IsValidLockOnWarpTarget(const AActor* TargetActor) const;
	void SetRuntimeDiagnostic(FString&& Diagnostic);

	void NotifyAttackStarted();
	void NotifyAttackEnded();
	bool PlayAttackMontage();
	void StartAttackFinishedEventTask();
	void StopAttackMontage(float OverrideBlendOutTime = -1.0f) const;
	void StartAttackTimelineTasks(float AttackDuration);

	/** 派生流程在完成自身校验后复用统一正常结束路径。 */
	void FinishAttackFromSpecialization();
	void CancelAttackFromSpecialization(FString&& Diagnostic = FString());

	bool IsRegisteredActionCurrent() const;
	bool IsConfiguredAttackMontageActive() const;
	UAnimInstance* GetAttackAnimInstance() const;

	UFUNCTION()
	void HandleAttackFinished();

	UFUNCTION()
	void HandleAttackFinishedEvent(FGameplayEventData Payload);

	UFUNCTION()
	void HandleAttackMontageCompleted();

	UFUNCTION()
	void HandleAttackMontageAborted();

	UFUNCTION()
	void HandleCombatHitConfirmed(const FADCombatHitEventData& HitData);

	bool IsMatchingSuccessfulHit(
		const FADCombatHitEventData& HitData,
		const AADCharacterBase* AvatarCharacter) const;
	bool TryClaimSuccessfulHitRulesForCurrentAction();

	UFUNCTION(BlueprintImplementableEvent, Category = "ActionDemo|Attack", meta = (DisplayName = "On Attack Started"))
	void K2_OnAttackStarted();

	UFUNCTION(BlueprintImplementableEvent, Category = "ActionDemo|Attack", meta = (DisplayName = "On Attack Finished"))
	void K2_OnAttackFinished();

	bool bCombatStateRegistered = false;
	int32 RegisteredActionSerial = INDEX_NONE;
	bool bAttackFinishTaskStarted = false;
	bool bAttackFinishedReceived = false;
	bool bIgnoreAttackMontageAbort = false;
	/** 同一 Action Serial 的多个命中窗口只允许结算一次 SuccessfulHitRules。 */
	int32 SuccessfulHitRulesAppliedActionSerial = INDEX_NONE;
	/** 当前攻击独占的 Warp/命中目标；不会写入镜头锁定 CurrentTarget。 */
	TWeakObjectPtr<AActor> AttackWarpTarget;

	/** 不是玩法状态，只用于串起 StateTree -> ASC -> Attack 的诊断因果链。 */
	FString RuntimeDiagnostic;

	UPROPERTY()
	TObjectPtr<UAbilityTask_PlayMontageAndWait> AttackMontageTask;

	UPROPERTY()
	TObjectPtr<UAbilityTask_WaitGameplayEvent> AttackFinishedEventTask;

#if WITH_DEV_AUTOMATION_TESTS
	friend class FADAbilityMechanicConditionsTest;
#endif
};
