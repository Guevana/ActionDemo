#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/ADAbilityAvailabilityTypes.h"
#include "GameplayEffectTypes.h"
#include "Input/Data/ADInputConfigData.h"
#include "UObject/Object.h"
#include "UI/Data/ADCombatUIConfigData.h"
#include "ADCombatUIViewModel.generated.h"

class AADPlayerCharacter;
class AADPlayerController;
class UADAbilityQueueComponent;
class UADAbilitySystemComponent;
class UGameplayAbility;
struct FAbilityEndedData;
struct FActiveGameplayEffect;
struct FADBufferedInputSnapshot;
struct FOnAttributeChangeData;

USTRUCT(BlueprintType)
struct ACTIONDEMO_API FADUIAttributeState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|UI")
	FName ViewId;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|UI")
	FText DisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|UI")
	bool bIsValid = false;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|UI")
	float CurrentValue = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|UI")
	float MaxValue = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|UI")
	float NormalizedValue = 0.0f;
};

USTRUCT(BlueprintType)
struct ACTIONDEMO_API FADUIAbilityState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|UI")
	FName ViewId;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|UI")
	FText DisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|UI")
	FGameplayTag ActionTag;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|UI")
	bool bIsGranted = false;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|UI")
	bool bIsActive = false;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|UI")
	bool bMechanicallyAvailable = false;

	/** 基础机制未满足时的拒绝阶段；HUD 用它区分未授予、缺条件与资源不足。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|UI")
	EADAbilityAvailabilityFailureStage FailureStage = EADAbilityAvailabilityFailureStage::InvalidRequest;
};

/** 一次战斗输入意图的只读快照；只描述「玩家按了什么」，不承诺任何执行结果。 */
USTRUCT(BlueprintType)
struct ACTIONDEMO_API FADUIInputObservation
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|UI")
	FGameplayTag InputTag;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|UI")
	EADInputDispatchMode DispatchMode = EADInputDispatchMode::DirectAbility;

	/** 缓冲写入成功或 Ability 激活成功；false 表示本次输入没有产生任何动作。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|UI")
	bool bAccepted = false;
};

/** 预输入槽位的存活状态；限时字段由 0.1 秒定时刷新推进，供 HUD 做倒计时。 */
USTRUCT(BlueprintType)
struct ACTIONDEMO_API FADUIBufferedInputState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|UI")
	FGameplayTag InputTag;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|UI")
	bool bHasBufferedInput = false;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|UI")
	int64 Revision = 0;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|UI")
	float RemainingSeconds = 0.0f;

	/** 相对 BufferedInputLifetime 的剩余比例，直接喂进度条。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|UI")
	float NormalizedRemaining = 0.0f;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FADUIAttributeStateChangedSignature, FName, ViewId, FADUIAttributeState, State);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FADUIAbilityStateChangedSignature, FName, ViewId, FADUIAbilityState, State);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FADUIFullSnapshotReadySignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FADUISnapshotClearedSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FADUIInputObservedSignature, FADUIInputObservation, Observation);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FADUIBufferedInputChangedSignature, FADUIBufferedInputState, State);

/**
 * 本地战斗 HUD 的只读数据适配层。
 * 只观察 ASC 与配置资产，不拥有或修改任何机制事实。
 */
UCLASS(BlueprintType)
class ACTIONDEMO_API UADCombatUIViewModel : public UObject
{
	GENERATED_BODY()

public:
	/** Controller 可为空：仅影响输入观察，机制快照仍按 Character 与 Config 建立。 */
	void BindToCharacter(
		AADPlayerController* Controller,
		AADPlayerCharacter* Character,
		UADCombatUIConfigData* Config);
	void Unbind();
	bool HasSnapshot() const { return BoundCharacter.IsValid() && BoundAbilitySystem.IsValid() && BoundConfig != nullptr; }

	UFUNCTION(BlueprintPure, Category = "ActionDemo|UI")
	FADUIBufferedInputState GetBufferedInputState() const { return BufferedInputState; }

	UFUNCTION(BlueprintPure, Category = "ActionDemo|UI")
	TArray<FADUIAttributeState> GetAttributeStates() const { return AttributeStates; }

	UFUNCTION(BlueprintPure, Category = "ActionDemo|UI")
	TArray<FADUIAbilityState> GetAbilityStates() const { return AbilityStates; }

	UFUNCTION(BlueprintCallable, Category = "ActionDemo|UI")
	void RefreshAbilityStates(bool bBroadcastChanges = true);

	UPROPERTY(BlueprintAssignable, Category = "ActionDemo|UI")
	FADUIAttributeStateChangedSignature OnAttributeStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "ActionDemo|UI")
	FADUIAbilityStateChangedSignature OnAbilityStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "ActionDemo|UI")
	FADUIFullSnapshotReadySignature OnFullSnapshotReady;

	/** 解绑后广播；监听方必须据此清空显示，否则会保留上一个 Pawn 的过期数值。 */
	UPROPERTY(BlueprintAssignable, Category = "ActionDemo|UI")
	FADUISnapshotClearedSignature OnSnapshotCleared;

	/** 每次经配置分发的战斗输入都会广播，被早退守卫拦下的输入不会到达这里。 */
	UPROPERTY(BlueprintAssignable, Category = "ActionDemo|UI")
	FADUIInputObservedSignature OnInputObserved;

	/** 预输入槽位状态变化：入队、被消费、过期、清空都会触发。 */
	UPROPERTY(BlueprintAssignable, Category = "ActionDemo|UI")
	FADUIBufferedInputChangedSignature OnBufferedInputChanged;

	virtual UWorld* GetWorld() const override;

private:
	struct FAttributeDelegateBinding
	{
		FGameplayAttribute Attribute;
		FDelegateHandle Handle;
	};

	void BuildInitialSnapshots();
	void BindRuntimeDelegates();
	void BindInputObservation(AADPlayerController* Controller);
	void StartRefreshTimer();

	/** 定时器回调：机制快照与预输入倒计时都属于限时状态，共用同一刷新节拍。 */
	void RefreshRuntimeState();
	void RefreshBufferedInputState();

	UFUNCTION()
	void HandleCombatInputObserved(
		FGameplayTag InputTag,
		EADInputDispatchMode DispatchMode,
		bool bAccepted);
	void HandleBufferedInputConsumed(const FADBufferedInputSnapshot& Snapshot);

	UADAbilityQueueComponent* GetBoundQueueComponent() const;

	void RefreshAttributeState(int32 Index, bool bBroadcastChanges);
	void HandleAttributeChanged(const FOnAttributeChangeData& ChangeData);
	void HandleAbilityCommitted(UGameplayAbility* Ability);
	void HandleAbilityEnded(const FAbilityEndedData& EndedData);
	void HandleActiveEffectAdded(
		UAbilitySystemComponent* TargetASC,
		const FGameplayEffectSpec& EffectSpec,
		FActiveGameplayEffectHandle EffectHandle);
	void HandleActiveEffectRemoved(const FActiveGameplayEffect& ActiveEffect);

	static bool AreAttributeStatesEqual(const FADUIAttributeState& Left, const FADUIAttributeState& Right);
	static bool AreAbilityStatesEqual(const FADUIAbilityState& Left, const FADUIAbilityState& Right);
	static bool AreBufferedInputStatesEqual(
		const FADUIBufferedInputState& Left,
		const FADUIBufferedInputState& Right);

	UPROPERTY(Transient)
	TObjectPtr<UADCombatUIConfigData> BoundConfig;

	UPROPERTY(Transient)
	TArray<FADUIAttributeState> AttributeStates;

	UPROPERTY(Transient)
	TArray<FADUIAbilityState> AbilityStates;

	UPROPERTY(Transient)
	FADUIBufferedInputState BufferedInputState;

	TWeakObjectPtr<AADPlayerCharacter> BoundCharacter;
	TWeakObjectPtr<AADPlayerController> BoundController;
	TWeakObjectPtr<UADAbilitySystemComponent> BoundAbilitySystem;
	FDelegateHandle BufferedInputConsumedHandle;
	TArray<FAttributeDelegateBinding> AttributeDelegateBindings;
	FDelegateHandle AbilityCommittedHandle;
	FDelegateHandle AbilityEndedHandle;
	FDelegateHandle ActiveEffectAddedHandle;
	FDelegateHandle ActiveEffectRemovedHandle;
	FTimerHandle AbilityRefreshTimerHandle;
};
