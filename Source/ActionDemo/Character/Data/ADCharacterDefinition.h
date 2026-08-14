#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Data/ADAbilitySet.h"
#include "AbilitySystem/Attributes/ADBaseAttributeSet.h"
#include "Components/Equipment/ADWeaponManagerComponent.h"
#include "Engine/DataAsset.h"
#include "ADCharacterDefinition.generated.h"

class UADInputConfigData;
class UADAerialCombatConfigData;
class UStateTree;

/**
 * 角色装配的不可变配方。
 * 运行时 Ability/GE 句柄、StateTree 状态、输入状态和武器实例仍由各自所有者保存。
 */
UCLASS(BlueprintType)
class ACTIONDEMO_API UADCharacterDefinition : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Character|Attributes")
	TSubclassOf<UADBaseAttributeSet> AttributeSetClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Character|Abilities")
	TArray<TObjectPtr<UADAbilitySet>> AbilitySets;

	/** 不适合跨角色复用的启动 GE；可复用 GE 应优先放入 AbilitySet。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Character|Attributes")
	TArray<FADAbilitySetGameplayEffect> StartupGameplayEffects;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Character|StateTree")
	TObjectPtr<UStateTree> CombatStateTree = nullptr;

	/** 仅玩家角色需要；敌人 Definition 可为空。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Character|Input")
	TObjectPtr<UADInputConfigData> InputConfig = nullptr;

	/** 角色空战探地与落地 Motion Warping 配置；为空时组件使用保守默认值。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Character|Aerial")
	TObjectPtr<UADAerialCombatConfigData> AerialCombatConfig = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Character|Weapon")
	TArray<FADWeaponSpawnConfig> WeaponSpawnConfigs;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Character|Weapon", meta = (ClampMin = "0"))
	int32 InitialWeaponIndex = 0;
};
