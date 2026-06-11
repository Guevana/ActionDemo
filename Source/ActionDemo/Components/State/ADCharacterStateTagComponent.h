#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ADCharacterStateTagComponent.generated.h"

class AADCharacterBase;
class UADAbilitySystemComponent;

/**
 * 角色稳定事实标签同步组件。
 * 首版只维护生命/移动这类来自角色本体的事实，不接管 Ability 或 Combat 的临时窗口标签。
 */
UCLASS(ClassGroup=(ActionDemo), BlueprintType, Blueprintable, meta=(BlueprintSpawnableComponent))
class ACTIONDEMO_API UADCharacterStateTagComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UADCharacterStateTagComponent();

	/** 缓存角色、ASC 和移动组件，并执行首次状态同步。 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|StateTags")
	void InitializeStateTags();

	/** 按当前 CharacterMovement MovementMode 同步 State.InAir / State.OnGround。 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|StateTags")
	void SyncMovementStateTags();

	/** 由角色移动模式变化入口转发。 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|StateTags")
	void HandleMovementModeChanged(EMovementMode PrevMovementMode, uint8 PreviousCustomMode);

	/** 标记角色死亡，并清理移动状态标签。 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|StateTags")
	void MarkDead();

	/** 显式清理移动状态标签。 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|StateTags")
	void ClearMovementStateTags();

	/** 查询 ASC 当前是否拥有指定状态标签。 */
	UFUNCTION(BlueprintPure, Category = "ActionDemo|StateTags")
	bool HasStateTag(FGameplayTag Tag, bool bExactMatch = false) const;

protected:
	virtual void BeginPlay() override;

private:
	void CacheOwnerReferences();
	void SetLooseTagEnabled(const FGameplayTag& Tag, bool bEnabled) const;
	bool HasExactOwnedTag(const FGameplayTag& Tag) const;

	UPROPERTY(Transient)
	TObjectPtr<AADCharacterBase> OwnerCharacter;

	UPROPERTY(Transient)
	TObjectPtr<UADAbilitySystemComponent> OwnerAbilitySystemComponent;

	UPROPERTY(Transient)
	TObjectPtr<UCharacterMovementComponent> OwnerMovementComponent;
};
