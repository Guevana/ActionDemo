#pragma once

#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "ADAnimNotifyState_CombatVFX.generated.h"

class UADCombatVFXProfile;

UCLASS(meta=(DisplayName="AD Combat VFX Window"))
class ACTIONDEMO_API UADAnimNotifyState_CombatVFX : public UAnimNotifyState
{
	GENERATED_BODY()
public:
	UADAnimNotifyState_CombatVFX();

	virtual FString GetNotifyName_Implementation() const override;
	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
#if WITH_EDITOR
	virtual bool ShouldFireInEditor() override { return true; }
#endif

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="ActionDemo|VFX")
	FName EventId;

#if WITH_EDITORONLY_DATA
	// Montage 预览世界没有角色战斗上下文，需显式指定仅供编辑器查找事件的 Profile。
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="ActionDemo|VFX|Preview")
	TObjectPtr<UADCombatVFXProfile> PreviewProfile = nullptr;
#endif
};
