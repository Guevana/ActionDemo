#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "ADCombatSequenceComponent.generated.h"

class AADPlayerCharacter;
class ALevelSequenceActor;
class APlayerController;
class UAnimSequenceBase;
class ULevelSequence;
class ULevelSequencePlayer;
class USceneComponent;

/** 大招 Sequence 的运行时原点策略。 */
UENUM(BlueprintType)
enum class EADCombatSequenceOriginPolicy : uint8
{
	SnapshotTransform,
	FollowLocation,
	FollowTransform
};

/**
 * 战斗特写 Sequence 的运行时所有者。
 * Montage 通知提供时机；本组件持有 Sequence、动态原点、输入/HUD/时间补偿和清理责任。
 */
UCLASS(ClassGroup=(ActionDemo), BlueprintType, meta=(BlueprintSpawnableComponent))
class ACTIONDEMO_API UADCombatSequenceComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UADCombatSequenceComponent();

	void BeginCombatSequence(
		int32 NotifyInstanceID,
		UAnimSequenceBase* SourceAnimation,
		ULevelSequence* Sequence,
		float NotifyTriggerTime,
		float TotalDuration,
		EADCombatSequenceOriginPolicy OriginPolicy,
		bool bHideCombatHUD,
		bool bFreezeLookInput,
		bool bIgnoreMovementInput,
		bool bCompensateOwnerTimeDilation);

	void UpdateCombatSequence(
		int32 NotifyInstanceID,
		UAnimSequenceBase* SourceAnimation,
		FGameplayTag ActionTag,
		int32 ActionSerial);

	void EndCombatSequence(
		int32 NotifyInstanceID,
		UAnimSequenceBase* SourceAnimation,
		FGameplayTag ActionTag,
		int32 ActionSerial);

	/** 死亡、换 Pawn 或 EndPlay 的强制清理入口。 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Camera")
	void ResetCombatSequence(bool bRestoreGameplayView = true);

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Camera")
	bool IsCombatSequenceActive() const { return ActiveSequencePlayer != nullptr; }

	/** 测试和运行时共用：仅更新位置时保留初始旋转。 */
	static FTransform ResolveOriginTransform(
		EADCombatSequenceOriginPolicy OriginPolicy,
		const FTransform& InitialTransform,
		const FTransform& CurrentOwnerTransform);

	/** 根据进入前基线抵消 Sequence 新增的世界时间缩放。 */
	static float ResolveCompensatedCustomTimeDilation(
		float InitialCustomTimeDilation,
		float InitialEffectiveTimeDilation,
		float CurrentEffectiveTimeDilation);

	/** 迟到的 Tick/End 必须完整匹配通知与动作上下文。 */
	static bool MatchesInstanceContext(
		int32 StoredNotifyInstanceID,
		const UAnimSequenceBase* StoredSourceAnimation,
		FGameplayTag StoredActionTag,
		int32 StoredActionSerial,
		int32 CallbackNotifyInstanceID,
		const UAnimSequenceBase* CallbackSourceAnimation,
		FGameplayTag CallbackActionTag,
		int32 CallbackActionSerial);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void HandleActionEnded(FGameplayTag ActionTag, int32 ActionSerial);
	AADPlayerCharacter* GetPlayerCharacter() const;
	bool IsActiveInstance(
		int32 NotifyInstanceID,
		UAnimSequenceBase* SourceAnimation,
		FGameplayTag ActionTag,
		int32 ActionSerial) const;
	bool IsActionContextCurrent() const;
	float ResolveCurrentMontageLocalTime() const;
	float ResolveSequenceDurationSeconds() const;
	float ResolveSequenceDisplayFrameSeconds() const;
	void EvaluateSequenceAtLocalTime(float LocalTime);
	void AttachSequenceCamerasToOrigin();
	void UpdateOriginAnchor();
	FTransform ResolveCurrentCharacterOriginTransform() const;
	void ApplyPresentationState();
	void RestorePresentationState();
	void BindOptionalActors();

	UPROPERTY(Transient)
	TObjectPtr<ULevelSequencePlayer> ActiveSequencePlayer;

	UPROPERTY(Transient)
	TObjectPtr<ALevelSequenceActor> ActiveSequenceActor;

	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> OriginAnchor;

	UPROPERTY(Transient)
	TObjectPtr<APlayerController> PresentationPlayerController;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequenceBase> ActiveSourceAnimation;

	UPROPERTY(Transient)
	TObjectPtr<ULevelSequence> ActiveSequence;

	int32 ActiveNotifyInstanceID = INDEX_NONE;
	FGameplayTag ActiveActionTag;
	int32 ActiveActionSerial = INDEX_NONE;
	float NotifyStartMontageTime = 0.0f;
	float NotifyDuration = 0.0f;
	float LastLocalTime = 0.0f;
	EADCombatSequenceOriginPolicy ActiveOriginPolicy = EADCombatSequenceOriginPolicy::FollowLocation;
	FTransform InitialOriginTransform = FTransform::Identity;

	bool bActiveHideCombatHUD = false;
	bool bActiveFreezeLookInput = false;
	bool bActiveIgnoreMovementInput = false;
	bool bActiveCompensateOwnerTimeDilation = false;
	bool bPresentationStateApplied = false;
	uint64 TimeCompensationHandle = 0;
	float InitialEffectiveTimeDilation = 1.0f;
};
