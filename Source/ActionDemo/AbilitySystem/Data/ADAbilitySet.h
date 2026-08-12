#pragma once

#include "CoreMinimal.h"
#include "ActiveGameplayEffectHandle.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "GameplayAbilitySpecHandle.h"
#include "ADAbilitySet.generated.h"

class UADAbilitySystemComponent;
class UADGameplayAbility;
class UGameplayEffect;

/** AbilitySet 中的一项 Ability 授予配置。 */
USTRUCT(BlueprintType)
struct FADAbilitySetAbility
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|AbilitySet")
	TSubclassOf<UADGameplayAbility> AbilityClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|AbilitySet", meta = (ClampMin = "1"))
	int32 AbilityLevel = 1;
};

/** AbilitySet 中的一项启动 GameplayEffect 配置。 */
USTRUCT(BlueprintType)
struct FADAbilitySetGameplayEffect
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|AbilitySet")
	TSubclassOf<UGameplayEffect> GameplayEffectClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|AbilitySet", meta = (ClampMin = "0.0"))
	float EffectLevel = 1.0f;
};

/** AbilitySet 中动作标签到已授予 Ability 的显式映射。 */
USTRUCT(BlueprintType)
struct FADAbilitySetActionBinding
{
	GENERATED_BODY()

	/** StateTree 和 AI 用来请求激活的动作标签。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|AbilitySet")
	FGameplayTag ActionTag;

	/** 必须同时出现在 Abilities 中，且 CDO 的 AbilityTag 必须与 ActionTag 一致。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|AbilitySet")
	TSubclassOf<UADGameplayAbility> AbilityClass;
};

/**
 * 一次 AbilitySet 授予产生的可回收句柄。
 * 句柄只属于接收授予的 ASC，不得跨角色实例复用。
 */
USTRUCT()
struct ACTIONDEMO_API FADAbilitySetGrantedHandles
{
	GENERATED_BODY()

	bool IsEmpty() const;
	void TakeFromAbilitySystem(UADAbilitySystemComponent* AbilitySystemComponent);

	/** 供 CharacterDefinition 记录自身启动 GE 的回收句柄。 */
	void AddGameplayEffectHandle(FActiveGameplayEffectHandle Handle);

private:
	friend class UADAbilitySet;

	TArray<FGameplayAbilitySpecHandle> AbilitySpecHandles;
	TArray<FActiveGameplayEffectHandle> GameplayEffectHandles;
};

/** 可复用的角色 Ability 与启动 GameplayEffect 配方。 */
UCLASS(BlueprintType)
class ACTIONDEMO_API UADAbilitySet : public UDataAsset
{
	GENERATED_BODY()

public:
	/**
	 * 把本集合授予 ASC，并把本次创建的句柄追加到 OutGrantedHandles。
	 * 只允许在 ASC OwnerActor 的 Authority 端调用。
	 */
	void GiveToAbilitySystem(
		UADAbilitySystemComponent* AbilitySystemComponent,
		FADAbilitySetGrantedHandles& OutGrantedHandles,
		UObject* SourceObject = nullptr) const;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|AbilitySet")
	TArray<FADAbilitySetAbility> Abilities;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|AbilitySet")
	TArray<FADAbilitySetGameplayEffect> GameplayEffects;

	/**
	 * 显式记录 StateTree/AI 使用的动作标签与已授予 Ability 的对应关系。
	 * 运行时仍由 ASC 按 Ability CDO 的 AbilityTag 激活；该表为配置审计和校验提供可见闭环。
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|AbilitySet")
	TArray<FADAbilitySetActionBinding> ActionBindings;
};
