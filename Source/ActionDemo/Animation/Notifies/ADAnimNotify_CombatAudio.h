#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "ADAnimNotify_CombatAudio.generated.h"

/**
 * Montage 攻击瞬态音通知。
 * 只声明 EventId，播放时机归 Montage；播放前校验当前动作、来源动画与动作 Serial，
 * 拒绝已被取消或切换的旧 Montage 迟到通知。
 */
UCLASS(meta = (DisplayName = "AD Combat Audio"))
class ACTIONDEMO_API UADAnimNotify_CombatAudio : public UAnimNotify
{
	GENERATED_BODY()

public:
	UADAnimNotify_CombatAudio();

	virtual FString GetNotifyName_Implementation() const override;
	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;

	/** 对应音频 Profile 中的事件 EventId。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ActionDemo|Audio")
	FName EventId;
};
