#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "Components/Camera/ADCombatSequenceComponent.h"
#include "ADAnimNotifyState_CombatSequence.generated.h"

class AADPlayerCharacter;
class ULevelSequence;

/** Montage 时间轴驱动的战斗特写 Level Sequence。 */
UCLASS(meta = (DisplayName = "AD Combat Sequence"))
class ACTIONDEMO_API UADAnimNotifyState_CombatSequence : public UAnimNotifyState
{
	GENERATED_BODY()

public:
	UADAnimNotifyState_CombatSequence();

	virtual FString GetNotifyName_Implementation() const override;

	virtual void NotifyBegin(
		USkeletalMeshComponent* MeshComp,
		UAnimSequenceBase* Animation,
		float TotalDuration,
		const FAnimNotifyEventReference& EventReference) override;

	virtual void NotifyTick(
		USkeletalMeshComponent* MeshComp,
		UAnimSequenceBase* Animation,
		float FrameDeltaTime,
		const FAnimNotifyEventReference& EventReference) override;

	virtual void NotifyEnd(
		USkeletalMeshComponent* MeshComp,
		UAnimSequenceBase* Animation,
		const FAnimNotifyEventReference& EventReference) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ActionDemo|Cinematic")
	TObjectPtr<ULevelSequence> Sequence;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ActionDemo|Cinematic")
	EADCombatSequenceOriginPolicy OriginPolicy = EADCombatSequenceOriginPolicy::FollowLocation;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ActionDemo|Cinematic")
	bool bHideCombatHUD = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ActionDemo|Cinematic")
	bool bFreezeLookInput = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ActionDemo|Cinematic")
	bool bIgnoreMovementInput = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ActionDemo|Cinematic")
	bool bCompensateOwnerTimeDilation = true;

private:
	AADPlayerCharacter* FindPlayerCharacter(USkeletalMeshComponent* MeshComp) const;
};
