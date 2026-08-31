#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ADCombatAudioProfile.generated.h"

class USoundBase;
class USoundAttenuation;
class USoundConcurrency;

/** 单个音频事件的播放方式。 */
UENUM(BlueprintType)
enum class EADCombatAudioPlayMode : uint8
{
	/** 非空间化，直接叠加在监听者上；适合玩家自身挥击、释放与短蓄力起止音。 */
	Sound2D UMETA(DisplayName = "2D (Non Spatialized)"),
	/** 挂接到角色骨骼/插槽的弱空间化播放。 */
	Attached UMETA(DisplayName = "Attached (Socket)"),
	/** 在指定世界位置播放；适合命中音。 */
	AtLocation UMETA(DisplayName = "At Location (World)")
};

/** 音频 Profile 内的单个事件：EventId 到随机 SoundBase 变体与播放配置的映射。 */
USTRUCT(BlueprintType)
struct FADCombatAudioEvent
{
	GENERATED_BODY()

	/** 事件标识；AnimNotify 与命中强度解析都用它查找本事件，Profile 内必须唯一。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|Audio")
	FName EventId;

	/** 播放方式；命中音使用 AtLocation，玩家自身瞬态音默认 2D。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|Audio")
	EADCombatAudioPlayMode PlayMode = EADCombatAudioPlayMode::Sound2D;

	/** 随机变体；播放时不连续重复同一变体，单变体事件总是原样播放。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|Audio")
	TArray<TObjectPtr<USoundBase>> Variants;

	/** 音量中心值，实际音量在 [Scale*(1-随机幅度), Scale*(1+随机幅度)] 内取值。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|Audio", meta = (ClampMin = "0.0", ClampMax = "4.0"))
	float VolumeScale = 1.0f;

	/** 音量随机幅度比例，0 表示固定音量。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|Audio", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float VolumeRandomDeviation = 0.0f;

	/** 音调中心值，实际音调在 [Scale*(1-随机幅度), Scale*(1+随机幅度)] 内取值。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|Audio", meta = (ClampMin = "0.05", ClampMax = "4.0"))
	float PitchScale = 1.0f;

	/** 音调随机幅度比例，0 表示固定音调。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|Audio", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float PitchRandomDeviation = 0.0f;

	/** 空间化衰减设置；仅 Attached/AtLocation 模式生效。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|Audio|Spatial")
	TObjectPtr<USoundAttenuation> Attenuation = nullptr;

	/** 并发设置；同帧多目标命中依赖它限流，避免音量叠爆。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|Audio|Spatial")
	TObjectPtr<USoundConcurrency> Concurrency = nullptr;

	/** Attached 模式的挂接骨骼/插槽；None 表示挂接到角色根组件。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|Audio|Spatial", meta = (EditCondition = "PlayMode == EADCombatAudioPlayMode::Attached", EditConditionHides))
	FName AttachSocketName;
};

/**
 * 战斗音频 Profile：把战斗事件（攻击瞬态、命中强度）映射到原生 SoundBase 变体与混音配置。
 * 只描述资产映射，不保存运行时状态；连续变体去重由音频组件持有。
 */
UCLASS(BlueprintType)
class ACTIONDEMO_API UADCombatAudioProfile : public UDataAsset
{
	GENERATED_BODY()

public:
	UADCombatAudioProfile();

	/** 事件列表；EventId 必须唯一，由 IsDataValid 强制。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Audio")
	TArray<FADCombatAudioEvent> Events;

	/** 按 EventId 查找事件；未配置时返回 nullptr，调用方安全跳过。 */
	const FADCombatAudioEvent* FindEvent(FName EventId) const;

	/** 是否已配置指定事件。 */
	UFUNCTION(BlueprintPure, Category = "ActionDemo|Audio")
	bool ContainsEvent(FName EventId) const;

	/**
	 * 选择本次播放的变体下标；多变体时避免与 LastSelectedIndex 连续重复。
	 * 纯逻辑函数，便于自动化测试。
	 */
	static bool SelectVariantIndex(int32 VariantCount, int32 LastSelectedIndex, int32& OutIndex);
};
