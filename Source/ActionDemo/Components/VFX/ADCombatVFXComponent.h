#pragma once

#include "Components/ActorComponent.h"
#include "Components/Combat/ADCombatHitTypes.h"
#include "ADCombatVFXComponent.generated.h"

class AADCharacterBase;
class ACharacter;
class UAnimSequenceBase;
class UMeshComponent;
class UNiagaraComponent;
struct FADCombatVFXEvent;

UCLASS(ClassGroup=(ActionDemo), BlueprintType, meta=(BlueprintSpawnableComponent))
class ACTIONDEMO_API UADCombatVFXComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UADCombatVFXComponent();
	void PlayNotifyBurst(FName EventId, const UAnimSequenceBase* SourceAnimation);
	void BeginNotifyWindow(FName EventId, const UAnimSequenceBase* SourceAnimation, uint32 NotifyInstanceId);
	void EndNotifyWindow(FName EventId, const UAnimSequenceBase* SourceAnimation, uint32 NotifyInstanceId);

	/** 消费确认命中时冻结的 Profile 与命中事实，不读取当前动作。 */
	UFUNCTION(BlueprintCallable, Category="ActionDemo|VFX")
	void PlayHitEvent(const FADCombatHitEventData& HitData);

	UFUNCTION(BlueprintCallable, Category="ActionDemo|VFX")
	void ResetActiveVFX();

	/** 运行时与有角色的编辑器预览共用的中心/脚下世界快照。 */
	static FTransform BuildCharacterTransform(const FADCombatVFXEvent& Event, const ACharacter& Character);

	/** 命中强度到 Profile Hit.* EventId 的固定映射；None 返回 None。 */
	static FName ResolveHitEventId(EADCombatImpactStrength Strength);

#if WITH_DEV_AUTOMATION_TESTS
	const UNiagaraComponent* DebugFindWindow(FName EventId, int32 Serial) const;
	int32 DebugHitEventCount = 0;
	FName DebugLastHitEventId;
	FTransform DebugLastHitTransform = FTransform::Identity;
#endif

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
#if WITH_DEV_AUTOMATION_TESTS
	friend class FADCombatVFXAttachComponentResolutionTest;
	friend class FADCombatVFXHitTransformTest;
	friend class FADCombatVFXHitChainTest;
#endif

	struct FWindowInstance
	{
		FGameplayTag ActionTag;
		int32 ActionSerial = INDEX_NONE;
		TWeakObjectPtr<const UAnimSequenceBase> SourceAnimation;
		uint32 NotifyInstanceId = 0;
		FName EventId;
		TWeakObjectPtr<UNiagaraComponent> Component;
		bool bAllowTail = true;
	};

	bool ResolveNotifyEvent(FName EventId, const UAnimSequenceBase* SourceAnimation, const FADCombatVFXEvent*& OutEvent, FGameplayTag& OutActionTag, int32& OutSerial) const;
	UMeshComponent* ResolveAttachComponent(const FADCombatVFXEvent& Event) const;
	bool ResolveSocketSnapshotTransform(const FADCombatVFXEvent& Event, FTransform& OutTransform) const;
	static FTransform BuildHitTransform(const FADCombatHitEventData& HitData);
	void ApplyUserParameters(UNiagaraComponent* Component, const FADCombatVFXEvent& Event) const;
	UNiagaraComponent* SpawnEvent(const FADCombatVFXEvent& Event, const FTransform* HitTransform, bool bWindow) const;

	UFUNCTION()
	void HandleCombatHitConfirmed(const FADCombatHitEventData& HitData);

	void HandleActionEnded(FGameplayTag ActionTag, int32 ActionSerial);
	void StopWindow(FWindowInstance& Instance);

	TArray<FWindowInstance> ActiveWindows;
};
