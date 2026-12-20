#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "InputActionValue.h"
#include "InputTriggers.h"
#include "Components/SlateWrapperTypes.h"
#include "Input/Data/ADInputConfigData.h"
#include "ADPlayerController.generated.h"

class UADCombatHUDWidget;
class UADCombatUIConfigData;
class UADCombatUIViewModel;
class UInputAction;
class UInputMappingContext;

/**
 * 一次战斗输入意图的只读观察，供 UI 做按下/接受/拒绝反馈。
 * 只是意图事实，不代表 Ability 一定执行成功；执行资格仍以 ASC 为准。
 * 拆成标量而非结构体，避免 ViewModel 头文件依赖本类的完整定义。
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(
	FADCombatInputObservedSignature,
	FGameplayTag, InputTag,
	EADInputDispatchMode, DispatchMode,
	bool, bAccepted);

UENUM(BlueprintType)
enum class EADPlayerMovementMode : uint8
{
	Free,
	LockOn
};

USTRUCT(BlueprintType)
struct FADLockOnMovementModeParams
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Movement")
	TObjectPtr<AActor> TargetActor = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Movement")
	float MinTargetDistance = 80.0f;

	/** 兼容旧字段名：为 false 时，贴身只移除相机相对移动中朝目标的分量。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Movement")
	bool bAllowForwardMoveAtCloseRange = false;
};

/**
 * 玩家控制器。
 * 输入来源、输入映射注入和玩家战斗输入分发统一放在控制器层处理。
 */
UCLASS()
class ACTIONDEMO_API AADPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AADPlayerController();

	virtual void SetupInputComponent() override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void SetPawn(APawn* InPawn) override;
	virtual void OnPossess(APawn* InPawn) override;

	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Movement")
	void SetFreeMovementMode();

	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Movement")
	void SetLockOnMovementMode(AActor* TargetActor, float MinTargetDistance = 80.0f, bool bAllowForwardMoveAtCloseRange = false);

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Movement")
	EADPlayerMovementMode GetPlayerMovementMode() const;

	/** Pawn 的 CharacterDefinition 就绪或切换时，原子地刷新其战斗输入绑定和 MappingContext。 */
	void RefreshConfiguredInputConfiguration();

	/** Pawn 装配完成或切换时刷新本地战斗 UI 的只读数据绑定。 */
	void RefreshCombatUIBinding();

	/** 每次经配置分发的战斗输入都会广播一次，被早退守卫拒绝的输入不广播。 */
	UPROPERTY(BlueprintAssignable, Category = "ActionDemo|Input")
	FADCombatInputObservedSignature OnCombatInputObserved;

	/** 大招电影镜头的 HUD 隐藏理由；退出时恢复进入前可见性。 */
	void SetCombatHUDHiddenByCinematic(bool bShouldHide);

protected:
	virtual void FlushPressedKeys() override;
	UFUNCTION()
	void Ability_HandleConfiguredCombatInputStarted(FInputActionValue ActionValue, float ElapsedTime, float TriggeredTime, const UInputAction* SourceAction);
	UFUNCTION()
	void Ability_HandleConfiguredCombatInputCanceled(FInputActionValue ActionValue, float ElapsedTime, float TriggeredTime, const UInputAction* SourceAction);
	/** 本 Controller 观察的战斗 UI 清单。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|UI")
	TObjectPtr<UADCombatUIConfigData> CombatUIConfig;

	/** 本地玩家创建的主战斗 HUD 类型。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|UI")
	TSubclassOf<UADCombatHUDWidget> CombatHUDWidgetClass;

	UPROPERTY(Transient)
	TObjectPtr<UADCombatUIViewModel> CombatUIViewModel;

	UPROPERTY(Transient)
	TObjectPtr<UADCombatHUDWidget> CombatHUDWidget;

	bool bCombatHUDHiddenByCinematic = false;
	bool bHasSavedPreCinematicHUDVisibility = false;
	ESlateVisibility PreCinematicHUDVisibility = ESlateVisibility::Visible;

	void InitializeCombatUI();
	void ShutdownCombatUI();
	void RefreshCombatHUDVisibility();

	/** 移动输入动作。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Input")
	TObjectPtr<UInputAction> MoveInputAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Input")
	ETriggerEvent MoveTriggerEvent = ETriggerEvent::Triggered;

	/** 视角输入动作。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Input")
	TObjectPtr<UInputAction> LookInputAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Input")
	ETriggerEvent LookTriggerEvent = ETriggerEvent::Triggered;

	/** 锁敌时在候选中左右选取，轴的负值向左，正值向右。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Input")
	TObjectPtr<UInputAction> SwitchTargetInputAction;

	void HandleSwitchTargetInput(const FInputActionValue& ActionValue);

	UFUNCTION()
	void Ability_HandleMoveInput(FInputActionValue ActionValue, float ElapsedTime, float TriggeredTime, const UInputAction* SourceAction);
	
	UFUNCTION()
	void Ability_HandleLookInput(FInputActionValue ActionValue, float ElapsedTime, float TriggeredTime, const UInputAction* SourceAction);

	/** 按DataAsset分发输入。 */
	UFUNCTION()
	void Ability_HandleConfiguredCombatInput(FInputActionValue ActionValue, float ElapsedTime, float TriggeredTime, const UInputAction* SourceAction);

	/** 松开按住式输入时，取消由同一 InputTag 激活的 Ability（如疾跑）。 */
	UFUNCTION()
	void Ability_HandleConfiguredCombatInputReleased(FInputActionValue ActionValue, float ElapsedTime, float TriggeredTime, const UInputAction* SourceAction);

	void BindConfiguredInputActions();
	void RebindConfiguredCombatInputActions();
	void InitializeConfiguredInputMappings();
	void ResetConfiguredInputMappings();
	void ReleaseConfiguredCombatInputs();

	void HandleFreeMoveInput(class AADPlayerCharacter* PlayerCharacter, const FVector2D& MovementInput);
	void HandleOutputCameraRelativeMoveInput(class AADPlayerCharacter* PlayerCharacter, const FVector2D& MovementInput);
	FVector BuildOutputCameraRelativeWorldInput(const FVector2D& MovementInput) const;
	static void ApplyWorldMovementInput(class AADPlayerCharacter* PlayerCharacter, const FVector& WorldInput);
	bool TryHandleLockOnMoveInput(class AADPlayerCharacter* PlayerCharacter, const FVector2D& MovementInput);
	bool IsValidLockOnMovementTarget(const AActor* TargetActor) const;

public:
	/** 连段窗口开启时重发仍有效的 StateTree 预输入；输入分发语义统一归 Controller。 */
	bool TryResendBufferedStateTreeInput();

protected:
	UADInputConfigData* GetResolvedInputConfig() const;
	const FADAbilityInputBinding* FindInputBindingByAction(const UInputAction* InputAction) const;
	class AADPlayerCharacter* GetControlledPlayerCharacter() const;

	bool bInputActionsBound = false;
	bool bInputMappingsInitialized = false;

	/** 仅记录本 Controller 为当前配置添加的绑定，切换 Pawn 时不得清理其他系统绑定。 */
	TArray<uint32> ConfiguredCombatInputBindingHandles;

	/** 仅记录本 Controller 注入的 MappingContext，保证角色切换不会残留旧角色映射。 */
	TArray<TObjectPtr<UInputMappingContext>> AppliedInputMappingContexts;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "ActionDemo|Movement")
	EADPlayerMovementMode PlayerMovementMode = EADPlayerMovementMode::Free;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "ActionDemo|Movement")
	FADLockOnMovementModeParams LockOnMovementModeParams;
};
