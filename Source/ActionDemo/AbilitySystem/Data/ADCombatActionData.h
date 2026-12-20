#pragma once

#include "CoreMinimal.h"
#include "Components/Combat/ADCombatCancelTypes.h"
#include "Engine/DataAsset.h"
#include "ADCombatActionData.generated.h"

class UADAttackPredictionData;

class UAnimMontage;
class UGameplayEffect;
class UADCombatAudioProfile;
class UADCombatVFXProfile;

/**
 * 动作配置数据资产。
 * 描述攻击动作的动画、伤害和攻击目标选择规则；具体 Warp 目标位置由 Montage 通知配置。
 */
UCLASS(BlueprintType)
class ACTIONDEMO_API UADCombatActionData : public UDataAsset
{
	GENERATED_BODY()

public:
	/** 敌人近战预测的机械生成缓存。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="ActionDemo|Prediction")
	TObjectPtr<UADAttackPredictionData> AttackPredictionData;
	UADCombatActionData();

	/** 攻击动作对应的 Montage。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Combat|Animation")
	TObjectPtr<UAnimMontage> AttackMontage;

	/** 攻击总时长，默认用于自动结束 Ability(一般需长于 Montage 长度)。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Combat|Animation", meta = (ClampMin = "0.0"))
	float DefaultAttackDuration = 0.35f;

	/** 无 Montage 或 Montage 未启动时，是否使用 DefaultAttackDuration 兜底结束 Ability。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Combat|Animation")
	bool bAutoEndAbility = true;

	/** 是否在激活后自动播放 Montage。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Combat|Animation")
	bool bAutoPlayMontage = true;

	/** 连段取消旧 Ability 时 Montage 的淡出时间。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Combat|Animation", meta = (ClampMin = "0.0"))
	float CancelMontageBlendOutTime = 0.08f;

	/** 当前动作允许被哪些输入或 Ability 取消。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Combat|Cancel")
	TArray<FADCombatCancelRule> CancelRules;

#if WITH_EDITORONLY_DATA
	/** 设计上不接受普通取消时记录原因。仅用于资产审查，不改变运行时取消或硬中断。 */
	UPROPERTY(EditDefaultsOnly, Category = "ActionDemo|Combat|Cancel")
	FString NoCancelReason;
#endif

	/** 本动作与命中共享的战斗音频 Profile；Montage 音频 Notify 的 EventId 必须存在于该 Profile。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Combat|Audio")
	TObjectPtr<UADCombatAudioProfile> CombatAudioProfile;

	/** 本动作的纯表现 VFX 事件映射；Montage 通知只声明 EventId。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Combat|VFX")
	TObjectPtr<UADCombatVFXProfile> CombatVFXProfile;

	/** 命中后由目标侧受击 Ability 应用的伤害 GameplayEffect。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Combat|Damage")
	TSubclassOf<UGameplayEffect> DamageEffectClass;

	/** 当前动作参与伤害公式的攻击力系数。最终伤害为 AttackPower * DamageScale - Defense。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Combat|Damage", meta = (ClampMin = "0.0"))
	float DamageScale = 1.0f;

	/** Commit 成功后是否冻结攻击目标，供 Montage 内的 AD MotionWarping 窗口消费。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Combat|MotionWarping")
	bool bUpdateLockOnWarpTargetOnCommit = true;

	/** 是否优先使用当前镜头锁定目标作为攻击 Motion Warping Target。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Combat|MotionWarping")
	bool bUseLockedTargetForWarping = true;

	/** 自由镜头下是否在附近自动选择敌人作为本次攻击的 Motion Warping Target；不会写入镜头锁定目标。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Combat|MotionWarping")
	bool bAcquireNearbyTargetForWarping = true;

	/** 自由镜头攻击自动选敌半径；只在未镜头锁敌且 bAcquireNearbyTargetForWarping 为 true 时使用。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Combat|MotionWarping", meta = (ClampMin = "0.0"))
	float NearbyTargetWarpingRadius = 600.0f;

};
