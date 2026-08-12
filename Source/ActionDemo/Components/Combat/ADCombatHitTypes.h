#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "ADCombatHitTypes.generated.h"

class AADCharacterBase;
class UGameplayEffect;

USTRUCT(BlueprintType)
struct FADCombatHitEventData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Hit")
	TObjectPtr<AADCharacterBase> InstigatorCharacter = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Hit")
	TObjectPtr<AADCharacterBase> TargetCharacter = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Hit")
	FGameplayTag SourceActionTag;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Hit")
	FGameplayTag HitEventTag;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Hit")
	FHitResult HitResult;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Hit")
	FVector HitLocation = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Hit")
	FVector HitNormal = FVector::UpVector;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Hit")
	FVector HitDirection = FVector::ForwardVector;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Hit")
	bool bHitLockedTarget = false;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Hit")
	float DamageScale = 1.0f;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Hit")
	TSubclassOf<UGameplayEffect> DamageEffectClass;
};

/**
 * 伤害结算请求。
 *
 * 命中只表达攻击意图；目标侧在进入 GE 前冻结本次公式所需的属性快照，
 * 由无状态公式入口将它变换为 FADDamageResult。不要再通过 Health 的前后差值反推结果。
 */
USTRUCT(BlueprintType)
struct FADDamageRequest
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Damage")
	TObjectPtr<AADCharacterBase> InstigatorCharacter = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Damage")
	TObjectPtr<AADCharacterBase> TargetCharacter = nullptr;

	/** 来源动作的伤害系数。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Damage")
	float DamageScale = 1.0f;

	/** 在伤害边界冻结的来源攻击力。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Damage")
	float AttackPower = 0.0f;

	/** 在伤害边界冻结的目标防御力。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Damage")
	float Defense = 0.0f;

	/** 发起本次伤害的动作标签。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Damage")
	FGameplayTag SourceActionTag;

	/** 实际应用的伤害 GameplayEffect 类。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Damage")
	TSubclassOf<UGameplayEffect> DamageEffectClass;
};

/**
 * 已结算的伤害结果。
 *
 * bHasDamage 表示公式给出正值；bApplied 只在 GE 确实接收该明确数值后置位，
 * 因而攻击方能区分“命中但被免疫”与“成功造成伤害”。
 */
USTRUCT(BlueprintType)
struct FADDamageResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Damage")
	FADDamageRequest Request;

	/** 公式结算出的最终伤害，不由 Health 差值推断。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Damage")
	float FinalDamage = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Damage")
	bool bHasDamage = false;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Damage")
	bool bApplied = false;

	/** GE 应用后目标是否进入死亡状态。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Damage")
	bool bKillingBlow = false;
};

/**
 * 旧版蓝图事件载荷。
 *
 * 保留此结构与 OnDamageDealt 的二进制/序列化兼容，避免已有蓝图在 R8 升级时出现
 * unknown struct。新代码应消费 FADDamageResult，完整请求快照由 OnDamageResolved 提供。
 */
USTRUCT(BlueprintType)
struct FADDamageDealtResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Damage")
	TObjectPtr<AADCharacterBase> InstigatorCharacter = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Damage")
	TObjectPtr<AADCharacterBase> TargetCharacter = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Damage")
	float FinalDamage = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Damage")
	float DamageScale = 1.0f;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Damage")
	bool bKillingBlow = false;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Damage")
	FGameplayTag SourceActionTag;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Damage")
	TSubclassOf<UGameplayEffect> DamageEffectClass;
};
