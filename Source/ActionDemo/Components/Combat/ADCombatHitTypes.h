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
 * 攻击方伤害结果。
 * 在目标侧 ApplyDamageEffect 完成后回传攻击者，携带实际伤害数值。
 */
USTRUCT(BlueprintType)
struct FADDamageDealtResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Damage")
	TObjectPtr<AADCharacterBase> InstigatorCharacter = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Damage")
	TObjectPtr<AADCharacterBase> TargetCharacter = nullptr;

	/** 实际扣除的生命值（正值）。0 表示未造成伤害。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Damage")
	float FinalDamage = 0.0f;

	/** 来源动作的伤害系数。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Damage")
	float DamageScale = 1.0f;

	/** 目标是否因本次伤害死亡。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Damage")
	bool bKillingBlow = false;

	/** 发起本次伤害的动作标签。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Damage")
	FGameplayTag SourceActionTag;

	/** 实际应用的伤害 GameplayEffect 类。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Damage")
	TSubclassOf<UGameplayEffect> DamageEffectClass;
};
