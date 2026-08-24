#pragma once

#include "CoreMinimal.h"
#include "GameplayEffectTypes.h"
#include "UObject/Object.h"
#include "UI/Data/ADCombatUIConfigData.h"
#include "ADCombatUIViewModel.generated.h"

class AADPlayerCharacter;
class UADAbilitySystemComponent;
class UGameplayAbility;
struct FAbilityEndedData;
struct FActiveGameplayEffect;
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
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FADUIAttributeStateChangedSignature, FName, ViewId, FADUIAttributeState, State);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FADUIAbilityStateChangedSignature, FName, ViewId, FADUIAbilityState, State);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FADUIFullSnapshotReadySignature);

/**
 * 本地战斗 HUD 的只读数据适配层。
 * 只观察 ASC 与配置资产，不拥有或修改任何机制事实。
 */
UCLASS(BlueprintType)
class ACTIONDEMO_API UADCombatUIViewModel : public UObject
{
	GENERATED_BODY()

public:
	void BindToCharacter(AADPlayerCharacter* Character, UADCombatUIConfigData* Config);
	void Unbind();

	UFUNCTION(BlueprintPure, Category = "ActionDemo|UI")
	TArray<FADUIAttributeState> GetAttributeStates() const { return AttributeStates; }

	UFUNCTION(BlueprintPure, Category = "ActionDemo|UI")
	TArray<FADUIAbilityState> GetAbilityStates() const { return AbilityStates; }

	UFUNCTION(BlueprintCallable, Category = "ActionDemo|UI")
	void RefreshAbilityStates();

	UPROPERTY(BlueprintAssignable, Category = "ActionDemo|UI")
	FADUIAttributeStateChangedSignature OnAttributeStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "ActionDemo|UI")
	FADUIAbilityStateChangedSignature OnAbilityStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "ActionDemo|UI")
	FADUIFullSnapshotReadySignature OnFullSnapshotReady;

	virtual UWorld* GetWorld() const override;

private:
	struct FAttributeDelegateBinding
	{
		FGameplayAttribute Attribute;
		FDelegateHandle Handle;
	};

	void BuildInitialSnapshots();
	void BindRuntimeDelegates();
	void StartRefreshTimer();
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

	UPROPERTY(Transient)
	TObjectPtr<UADCombatUIConfigData> BoundConfig;

	UPROPERTY(Transient)
	TArray<FADUIAttributeState> AttributeStates;

	UPROPERTY(Transient)
	TArray<FADUIAbilityState> AbilityStates;

	TWeakObjectPtr<AADPlayerCharacter> BoundCharacter;
	TWeakObjectPtr<UADAbilitySystemComponent> BoundAbilitySystem;
	TArray<FAttributeDelegateBinding> AttributeDelegateBindings;
	FDelegateHandle AbilityCommittedHandle;
	FDelegateHandle AbilityEndedHandle;
	FDelegateHandle ActiveEffectAddedHandle;
	FDelegateHandle ActiveEffectRemovedHandle;
	FTimerHandle AbilityRefreshTimerHandle;
};
