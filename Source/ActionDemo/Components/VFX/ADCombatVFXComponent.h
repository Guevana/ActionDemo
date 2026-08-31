#pragma once

#include "Components/ActorComponent.h"
#include "Components/Combat/ADCombatHitTypes.h"
#include "ADCombatVFXComponent.generated.h"

class AADCharacterBase;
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

	UFUNCTION(BlueprintCallable, Category="ActionDemo|VFX")
	void PlayHitEvent(const FADCombatHitEventData& HitData);

	UFUNCTION(BlueprintCallable, Category="ActionDemo|VFX")
	void ResetActiveVFX();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
#if WITH_DEV_AUTOMATION_TESTS
	friend class FADCombatVFXAttachComponentResolutionTest;
#endif

	struct FWindowInstance
	{
		FGameplayTag ActionTag;
		int32 ActionSerial = INDEX_NONE;
		TObjectPtr<const UAnimSequenceBase> SourceAnimation = nullptr;
		uint32 NotifyInstanceId = 0;
		FName EventId;
		TObjectPtr<UNiagaraComponent> Component = nullptr;
		bool bAllowTail = true;
	};

	bool ResolveNotifyEvent(FName EventId, const UAnimSequenceBase* SourceAnimation, const FADCombatVFXEvent*& OutEvent, FGameplayTag& OutActionTag, int32& OutSerial) const;
	UMeshComponent* ResolveAttachComponent(const FADCombatVFXEvent& Event) const;
	bool ResolveSocketSnapshotTransform(const FADCombatVFXEvent& Event, FTransform& OutTransform) const;
	void ApplyUserParameters(UNiagaraComponent* Component, const FADCombatVFXEvent& Event) const;
	UNiagaraComponent* SpawnEvent(const FADCombatVFXEvent& Event, const FVector* WorldLocation, bool bWindow) const;
	void HandleActionEnded(FGameplayTag ActionTag, int32 ActionSerial);
	void StopWindow(FWindowInstance& Instance);
	FName ResolveHitEventId(EADCombatImpactStrength Strength) const;

	TArray<FWindowInstance> ActiveWindows;
};
