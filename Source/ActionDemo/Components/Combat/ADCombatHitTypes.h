#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Components/Combat/ADHitWindowIdentity.h"
#include "ADCombatHitTypes.generated.h"

class AADCharacterBase;
class UGameplayEffect;
class UADCombatAudioProfile;
class UADCombatVFXProfile;

/** 命中窗口的局部停顿配方；秒数不受角色或世界时间倍率影响。 */
USTRUCT(BlueprintType)
struct ACTIONDEMO_API FADHitStopSpec
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hit Stop")
	bool bEnabled = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hit Stop", meta=(EditCondition="bEnabled", ClampMin="0.01", ClampMax="1.0"))
	float AttackerTimeScale = 0.1f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hit Stop", meta=(EditCondition="bEnabled", ClampMin="0.0", ClampMax="0.2", Units="s"))
	float AttackerDurationSeconds = 0.05f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hit Stop", meta=(EditCondition="bEnabled", ClampMin="0.01", ClampMax="1.0"))
	float TargetTimeScale = 0.1f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hit Stop", meta=(EditCondition="bEnabled", ClampMin="0.0", ClampMax="0.2", Units="s"))
	float TargetDurationSeconds = 0.05f;
	bool IsValid() const
	{
		return FMath::IsFinite(AttackerTimeScale) && FMath::IsFinite(TargetTimeScale)
			&& FMath::IsFinite(AttackerDurationSeconds) && FMath::IsFinite(TargetDurationSeconds)
			&& AttackerTimeScale >= 0.01f && AttackerTimeScale <= 1.f
			&& TargetTimeScale >= 0.01f && TargetTimeScale <= 1.f
			&& AttackerDurationSeconds >= 0.f && AttackerDurationSeconds <= 0.2f
			&& TargetDurationSeconds >= 0.f && TargetDurationSeconds <= 0.2f;
	}
};

/**
 * 命中强度等级，由 HitProfile 配置并在命中窗口开启时冻结进来源上下文。
 * 音频与 VFX 组件用它选择命中表现事件；None 表示未配置，表现安全跳过。
 */
UENUM(BlueprintType)
enum class EADCombatImpactStrength : uint8
{
	None UMETA(DisplayName = "None"),
	Light UMETA(DisplayName = "Light"),
	Medium UMETA(DisplayName = "Medium"),
	Heavy UMETA(DisplayName = "Heavy"),
	Burst UMETA(DisplayName = "Burst")
};

/** 命中对目标施加的非伤害反应。该数据在命中窗口开启时随动作上下文一起冻结。 */
USTRUCT(BlueprintType)
struct FADTargetHitReactionSpec
{
	GENERATED_BODY()

	/** 仅在目标处于地面时发起挑飞；目标已在空中时只刷新滞空。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|HitReaction")
	bool bLaunchTarget = false;

	/** 以攻击者水平朝向为基准的局部速度（X=Forward, Y=Right, Z=Up，cm/s）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|HitReaction", meta = (EditCondition = "bLaunchTarget"))
	FVector LaunchVelocity = FVector(150.0f, 0.0f, 650.0f);
};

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

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Hit")
	FADTargetHitReactionSpec TargetReaction;

	UPROPERTY(BlueprintReadOnly, Category="ActionDemo|Hit|Hit Stop")
	FADHitStopSpec HitStop;

	/** 命中窗口开启时冻结的战斗音频 Profile；投射物或异步命中不得再读取后来切换的动作。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Hit|Audio")
	TObjectPtr<UADCombatAudioProfile> CombatAudioProfile = nullptr;

	/** 随命中窗口冻结的 VFX Profile；真实命中特效不得读取后来切换的动作配置。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Hit|VFX")
	TObjectPtr<UADCombatVFXProfile> CombatVFXProfile = nullptr;

	/** 命中窗口开启时从 HitProfile 冻结的命中强度；同时驱动命中音与命中特效。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Hit|Impact")
	EADCombatImpactStrength ImpactStrength = EADCombatImpactStrength::None;

	bool IsValid() const
	{
		return InstigatorCharacter != nullptr && SourceActionTag.IsValid() && SourceActionSerial != INDEX_NONE;
	}
};

USTRUCT(BlueprintType)
struct FADCombatHitEventData
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadOnly, Category="ActionDemo|Hit") FADHitWindowIdentity WindowIdentity;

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

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Hit")
	FADTargetHitReactionSpec TargetReaction;

	UPROPERTY(BlueprintReadOnly, Category="ActionDemo|Hit|Hit Stop")
	FADHitStopSpec HitStop;

	/** 与来源动作一起冻结的音频 Profile；表现层只消费这份快照。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Hit|Audio")
	TObjectPtr<UADCombatAudioProfile> CombatAudioProfile = nullptr;

	/** 与来源动作一起冻结的 VFX Profile；命中特效不读取当前动作。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Hit|VFX")
	TObjectPtr<UADCombatVFXProfile> CombatVFXProfile = nullptr;

	/** 与来源动作一起冻结的命中强度，同时驱动命中音与命中特效事件。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Hit|Impact")
	EADCombatImpactStrength ImpactStrength = EADCombatImpactStrength::None;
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

/** 伤害应用成功后交给目标反应系统的唯一输入。 */
USTRUCT(BlueprintType)
struct FADResolvedCombatHit
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Hit")
	FADCombatHitEventData HitData;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Hit")
	FADDamageResult DamageResult;
};

/**
 * GameplayEvent 的瞬时完整命中载荷。
 * OptionalObject 继续承载伤害 GE 类；本对象放在 OptionalObject2，仅在同步事件分发期间使用。
 */
UCLASS(BlueprintType)
class ACTIONDEMO_API UADCombatHitEventPayload : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Hit")
	FADCombatHitEventData HitData;
};
