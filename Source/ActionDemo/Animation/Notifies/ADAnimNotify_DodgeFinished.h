// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "ADAnimNotify_DodgeFinished.generated.h"

/** 闪避位移段完成通知。发送来源 Montage，供 Ability 决定退出或继续站定段。 */
UCLASS(meta = (DisplayName = "AD Dodge Finished"))
class ACTIONDEMO_API UADAnimNotify_DodgeFinished : public UAnimNotify
{
	GENERATED_BODY()

public:
	virtual FString GetNotifyName_Implementation() const override;

	virtual void Notify(
		USkeletalMeshComponent* MeshComp,
		UAnimSequenceBase* Animation,
		const FAnimNotifyEventReference& EventReference) override;
};
