#pragma once

#include "CoreMinimal.h"
#include "EditorValidatorBase.h"
#include "ADCombatAssetValidators.generated.h"

/**
 * 动作数据资产校验：
 * Error   - 自动播放的攻击 Montage 缺少 AD Attack Finished 通知（会导致动作永久占用）；
 *           取消规则没有任何匹配字段（运行时静默不匹配，等于配置无效）。
 * Warning - 没有配置任何取消规则；Motion Warping Target 名与 Montage Notify 不一致。
 */
UCLASS()
class UADAssetValidator_CombatAction : public UEditorValidatorBase
{
	GENERATED_BODY()

protected:
	virtual bool CanValidateAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& InContext) const override;
	virtual EDataValidationResult ValidateLoadedAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& Context) override;
};

/** 输入配置资产校验：绑定缺 InputAction/InputTag 为 Error，重复 InputTag 为 Warning。 */
UCLASS()
class UADAssetValidator_InputConfig : public UEditorValidatorBase
{
	GENERATED_BODY()

protected:
	virtual bool CanValidateAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& InContext) const override;
	virtual EDataValidationResult ValidateLoadedAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& Context) override;
};

/** 敌人配置资产校验：敌人不得引用玩家角色目录下的 Ability（资产边界规则）。 */
UCLASS()
class UADAssetValidator_EnemyConfig : public UEditorValidatorBase
{
	GENERATED_BODY()

protected:
	virtual bool CanValidateAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& InContext) const override;
	virtual EDataValidationResult ValidateLoadedAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& Context) override;
};

/** CharacterDefinition 校验：装配引用有效，DirectAbility 输入必须能在 AbilitySet 中找到授予方。 */
UCLASS()
class UADAssetValidator_CharacterDefinition : public UEditorValidatorBase
{
	GENERATED_BODY()

protected:
	virtual bool CanValidateAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& InContext) const override;
	virtual EDataValidationResult ValidateLoadedAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& Context) override;
};
