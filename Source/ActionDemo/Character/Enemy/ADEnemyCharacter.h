#pragma once

#include "CoreMinimal.h"
#include "Character/Base/ADCharacterBase.h"
#include "Components/Combat/ADActionFreezableInterface.h"
#include "Components/Combat/ADCombatHitReceiverInterface.h"
#include "ADEnemyCharacter.generated.h"

class UADEnemyConfigData;
class UADEnemyHitReactionConfigData;
class UADEnemyHitReactionComponent;
class UADEnemyAttributeSet;
class AADEnemyCharacter;
class UADEnemyCombatBehaviorComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FADEnemyDeathSignature, AADEnemyCharacter*, DeadEnemy);

/**
 * 敌人角色基类。
 * 保持轻量：负责敌人配置、已结算受击/冻结接口转发和死亡广播。
 */
UCLASS()
class ACTIONDEMO_API AADEnemyCharacter : public AADCharacterBase, public IADCombatHitReceiverInterface, public IADActionFreezableInterface
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category="ActionDemo|Enemy") UADEnemyCombatBehaviorComponent* GetCombatBehaviorComponent() const { return CombatBehaviorComponent; }
	AADEnemyCharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Enemy")
	UADEnemyConfigData* GetEnemyConfig() const;

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Enemy")
	UADEnemyAttributeSet* GetADEnemyAttributeSet() const;

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Enemy")
	UADEnemyHitReactionComponent* GetEnemyHitReactionComponent() const;

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Enemy")
	UADEnemyHitReactionConfigData* GetEnemyHitReactionConfig() const;

	virtual void ReceiveResolvedCombatHit_Implementation(const FADResolvedCombatHit& ResolvedHit) override;
	virtual void FreezeCurrentAction_Implementation(float Duration) override;
	virtual void HandleDeath_Implementation() override;

	UPROPERTY(BlueprintAssignable, Category = "ActionDemo|Enemy")
	FADEnemyDeathSignature OnEnemyDeath;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="ActionDemo|Components") TObjectPtr<UADEnemyCombatBehaviorComponent> CombatBehaviorComponent;
	virtual void BeginPlay() override;
	virtual void PossessedBy(AController* NewController) override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Config")
	TObjectPtr<UADEnemyConfigData> EnemyConfig;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Config")
	TObjectPtr<UADEnemyHitReactionConfigData> EnemyHitReactionConfig;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ActionDemo|Components")
	TObjectPtr<UADEnemyHitReactionComponent> EnemyHitReactionComponent;

};
