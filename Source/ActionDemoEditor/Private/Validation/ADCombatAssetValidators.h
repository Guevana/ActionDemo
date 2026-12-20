#pragma once

#include "CoreMinimal.h"
#include "EditorValidatorBase.h"
#include "ADCombatAssetValidators.generated.h"

/** 命中 Profile 校验：模式、形状、锚点、采样预算与投射物配置必须可执行。 */
UCLASS()
class UADAssetValidator_HitDetectionProfile : public UEditorValidatorBase
{
	GENERATED_BODY()

protected:
	virtual bool CanValidateAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& InContext) const override;
	virtual EDataValidationResult ValidateLoadedAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& Context) override;
};

/**
 * 动作数据资产校验：
 * Error   - 自动播放的攻击 Montage 缺少 AD Attack Finished 通知（会导致动作永久占用）；
 *           取消规则没有任何匹配字段；自由镜头自动选敌半径无效；空中动作缺连段族、下坠通知或根运动。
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

/** 所有 /Game 动画统一使用 AD MotionWarping，并在保存期拦截无效的 Warp 配置。 */
UCLASS()
class UADAssetValidator_MotionWarpingAnimation : public UEditorValidatorBase
{
	GENERATED_BODY()

protected:
	virtual bool CanValidateAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& InContext) const override;
	virtual EDataValidationResult ValidateLoadedAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& Context) override;
};

/** 输入配置资产校验：覆盖必填项、重复资产、分发/释放组合与持续缓冲触发器。 */
UCLASS()
class UADAssetValidator_InputConfig : public UEditorValidatorBase
{
	GENERATED_BODY()

protected:
	virtual bool CanValidateAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& InContext) const override;
	virtual EDataValidationResult ValidateLoadedAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& Context) override;
};

/** Feixue 玩家 StateTree 校验：执行任务必须声明与缓冲事件对应的 ConsumedInputTag。 */
UCLASS()
class UADAssetValidator_PlayerCombatStateTree : public UEditorValidatorBase
{
	GENERATED_BODY()

protected:
	virtual bool CanValidateAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& InContext) const override;
	virtual EDataValidationResult ValidateLoadedAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& Context) override;
};

/** 已装配战斗树的玩家必须具备 Montage 播放条件。 */
UCLASS()
class UADAssetValidator_PlayerCharacterBlueprint : public UEditorValidatorBase
{
	GENERATED_BODY()

protected:
	virtual bool CanValidateAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& InContext) const override;
	virtual EDataValidationResult ValidateLoadedAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& Context) override;
};

/** Ability 蓝图校验：按实际派生类检查 Dodge、Jump、普通空攻和下落攻击协议。 */
UCLASS()
class UADAssetValidator_GameplayAbilityBlueprint : public UEditorValidatorBase
{
	GENERATED_BODY()

protected:
	virtual bool CanValidateAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& InContext) const override;
	virtual EDataValidationResult ValidateLoadedAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& Context) override;
};

/** CharacterDefinition 校验：装配引用有效，DirectAbility 输入必须闭环，敌人定义不得授予玩家目录 Ability。 */
UCLASS()
class UADAssetValidator_CharacterDefinition : public UEditorValidatorBase
{
	GENERATED_BODY()

protected:
	virtual bool CanValidateAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& InContext) const override;
	virtual EDataValidationResult ValidateLoadedAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& Context) override;
};

/** 战斗 UI 配置校验：观察项必须具有稳定、唯一且可执行的标识与事实引用。 */
UCLASS()
class UADAssetValidator_CombatUIConfig : public UEditorValidatorBase
{
	GENERATED_BODY()

protected:
	virtual bool CanValidateAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& InContext) const override;
	virtual EDataValidationResult ValidateLoadedAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& Context) override;
};

/** 敌人受击配置校验：Air/Ground 两套 Montage 的 Section、拓扑和 Hold Pose 必须形成闭环。 */
UCLASS()
class UADAssetValidator_EnemyHitReactionConfig : public UEditorValidatorBase
{
	GENERATED_BODY()

protected:
	virtual bool CanValidateAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& InContext) const override;
	virtual EDataValidationResult ValidateLoadedAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& Context) override;
};

/**
 * 战斗音频 Profile 校验：EventId 非空且唯一、变体非空且无空引用、音量/音调数值、
 * 衰减与并发配置合法（2D 模式配置衰减为 Warning）。
 */
UCLASS()
class UADAssetValidator_CombatAudioProfile : public UEditorValidatorBase
{
	GENERATED_BODY()

protected:
	virtual bool CanValidateAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& InContext) const override;
	virtual EDataValidationResult ValidateLoadedAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& Context) override;
};
