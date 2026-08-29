#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "ADCombatHitTypes.generated.h"

class AADCharacterBase;
class UGameplayEffect;

/**
 * 命中窗口开始时冻结的来源动作事实。
 * 连续 Sweep 与投射物只能消费这份快照，禁止在迟到命中时读取另一个当前动作。
 */
USTRUCT(BlueprintType)
struct FADHitSourceContext
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Hit")
	TObjectPtr<AADCharacterBase> InstigatorCharacter = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Hit")
	/** 本次攻击在 Commit 时冻结的目标；可能来自镜头锁敌，也可能是自由镜头下的自动选敌。 */
	TObjectPtr<AADCharacterBase> AttackTargetCharacter = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Hit")
	FGameplayTag SourceActionTag;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Hit")
	int32 SourceActionSerial = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Hit")
	FGameplayTag HitEventTag;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Hit")
	float DamageScale = 1.0f;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Hit")
	TSubclassOf<UGameplayEffect> DamageEffectClass;

	bool IsValid() const
	{
		return InstigatorCharacter != nullptr && SourceActionTag.IsValid() && SourceActionSerial != INDEX_NONE;
	}
};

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
	int32 SourceActionSerial = INDEX_NONE;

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
	/** 命中目标是否等于动作冻结的攻击目标；该目标不一定是镜头锁定目标。 */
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
