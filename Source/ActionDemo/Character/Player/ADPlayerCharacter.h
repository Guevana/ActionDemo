#pragma once

#include "CoreMinimal.h"
#include "Character/Base/ADCharacterBase.h"
#include "GameplayTagContainer.h"
#include "ADPlayerCharacter.generated.h"

class UADInputConfigData;
class UADCombatCameraComponent;
class UADCombatSequenceComponent;
class UADLockOnControlComponent;
class UADPlayerAttributeSet;
class UGameplayCameraComponent;
class UStateTreeComponent;

/**
 * 玩家角色基类。
 * 保持实体装配与生命周期职责，玩家输入绑定与分发统一由 PlayerController 处理。
 */
UCLASS()
class ACTIONDEMO_API AADPlayerCharacter : public AADCharacterBase
{
	GENERATED_BODY()

public:
	AADPlayerCharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	UFUNCTION(BlueprintPure, Category = "ActionDemo|StateTree")
	UStateTreeComponent* GetCombatStateTreeComponent() const;

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Character")
	UADPlayerAttributeSet* GetADPlayerAttributeSet() const;

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Camera")
	UGameplayCameraComponent* GetCameraComponent() const;

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Camera")
	UADCombatCameraComponent* GetCombatCameraComponent() const;

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Camera")
	UADCombatSequenceComponent* GetCombatSequenceComponent() const;

	/** 大招特写期间冻结视角输入；由 CombatCameraComponent 汇总活动窗口后写入。 */
	void SetCombatCameraLookInputLocked(bool bInLocked);

	/** Level Sequence 特写期间冻结视角输入；与动作 Camera Rig 的锁理由独立。 */
	void SetCombatSequenceLookInputLocked(bool bInLocked);

	/** 锁敌期间冻结手动视角；由 LockOnControlComponent 持有，独立于动作镜头。 */
	void SetLockOnLookInputLocked(bool bInLocked);

	/** 任意镜头机制冻结视角输入时均返回 true。 */
	bool IsLookInputLocked() const;

protected:
	virtual void BeginPlay() override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void UnPossessed() override;
	virtual void HandleDeath_Implementation() override;
	virtual UStateTreeComponent* GetDefinitionStateTreeComponent() const override;
	virtual void HandleCharacterDefinitionAssemblyReady() override;

	/** 连段窗口开启时，将仍然有效的预输入重新发送给 StateTree。 */
	UFUNCTION()
	void HandleComboWindowOpened();

	/** 任意取消窗口开启时，重试仍然有效的 DirectAbility 预输入。 */
	UFUNCTION()
	void HandleTaggedCancelWindowOpened(FGameplayTag WindowTag);

	/** Gameplay Camera System 相机组件，替代 SpringArm + Camera。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ActionDemo|Camera")
	TObjectPtr<UGameplayCameraComponent> CameraComponent;

	/** 动作相机 Rig、参数覆盖与重叠通知的运行时所有者。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ActionDemo|Camera")
	TObjectPtr<UADCombatCameraComponent> CombatCameraComponent;

	/** Level Sequence 战斗特写、HUD/输入与时间补偿的运行时所有者。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ActionDemo|Camera")
	TObjectPtr<UADCombatSequenceComponent> CombatSequenceComponent;

	/** 大招特写的独立输入锁理由。 */
	bool bCombatCameraLookInputLocked = false;

	/** Level Sequence 特写的独立输入锁理由。 */
	bool bCombatSequenceLookInputLocked = false;

	/** 锁敌的独立输入锁理由。 */
	bool bLockOnLookInputLocked = false;

	/** 玩家战斗 StateTree 组件。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ActionDemo|StateTree")
	TObjectPtr<UStateTreeComponent> CombatStateTreeComponent;

	/** 锁定状态下的玩家朝向控制。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ActionDemo|Target")
	TObjectPtr<UADLockOnControlComponent> LockOnControlComponent;
};
