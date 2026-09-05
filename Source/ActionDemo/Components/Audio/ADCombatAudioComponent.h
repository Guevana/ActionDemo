#pragma once

#include "Components/Combat/ADCombatHitTypes.h"
#include "Components/Audio/ADCombatAudioProfile.h"
#include "Components/ActorComponent.h"
#include "UObject/ObjectKey.h"
#include "ADCombatAudioComponent.generated.h"

class AADCharacterBase;
class UAnimSequenceBase;
class USoundBase;
struct FADCombatAudioEvent;

/**
 * 战斗音频组件：播放攻击瞬态音（AnimNotify 驱动）与命中音（真实命中事件驱动）。
 * 只负责资产映射解析与播放，不持有 Montage 时机；专用服务器不播放，首期不复制音频事件。
 */
UCLASS(ClassGroup=(ActionDemo), BlueprintType, meta=(BlueprintSpawnableComponent))
class ACTIONDEMO_API UADCombatAudioComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UADCombatAudioComponent();

	/** 播放攻击瞬态音；缺失 Profile、缺失事件或无音频变体时安全跳过并写 LogActionDemoAudio 警告。 */
	void PlayNotifyEvent(FName EventId, const UAnimSequenceBase* SourceAnimation);

	/** 防御成功的条件化表现入口。 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Audio")
	void PlayDefenseSuccess(const UADCombatAudioProfile* Profile, FName EventId);

	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Audio")
	void PlayHitImpact(const FADCombatHitEventData& HitData);

	/** 命中强度到 Profile 内命中事件 EventId 的映射；None 返回 None。 */
	static FName ResolveImpactEventId(EADCombatImpactStrength Strength);

	/** 按事件配置解析本次播放的音量与音调随机值。 */
	static void ResolveVolumeAndPitch(const FADCombatAudioEvent& Event, float& OutVolume, float& OutPitch);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** 统一播放入口：根据事件配置选择 2D/Attached/AtLocation 播放。 */
	void PlayCombatSound(const UADCombatAudioProfile* Profile, const FADCombatAudioEvent& Event, const FVector& Location);

	/** 绑定真实命中事件。 */
	UFUNCTION()
	void HandleCombatHitConfirmed(const FADCombatHitEventData& HitData);

	AADCharacterBase* GetOwnerCharacter() const;

	/** 每个 (Profile, Event) 记住上一次选中的变体下标，实现不连续重复。 */
	TMap<TPair<FObjectKey, FName>, int32> LastSelectedVariantIndex;

public:
	/// 以下为自动化测试观测计数（非 UPROPERTY，不进入资产与序列化）。
	int32 DebugNotifyEventCount = 0;
	FName DebugLastNotifyEventId;
	int32 DebugHitImpactCount = 0;
	FName DebugLastImpactEventId;
	EADCombatImpactStrength DebugLastImpactStrength = EADCombatImpactStrength::None;
	FName DebugLastVariantEventId;
	int32 DebugLastVariantIndex = INDEX_NONE;
};
