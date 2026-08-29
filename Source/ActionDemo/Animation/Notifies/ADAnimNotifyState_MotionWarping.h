#pragma once

#include "CoreMinimal.h"
#include "AnimNotifyState_MotionWarping.h"
#include "ADAnimNotifyState_MotionWarping.generated.h"

/**
 * 项目统一的 Motion Warping 窗口。
 * 保留引擎 RootMotionModifier 的所有配置，仅追加敌人碰撞策略。
 */
UCLASS(meta = (DisplayName = "AD MotionWarping"))
class ACTIONDEMO_API UADAnimNotifyState_MotionWarping : public UAnimNotifyState_MotionWarping
{
	GENERATED_BODY()

public:
	virtual FString GetNotifyName_Implementation() const override;

	/** 本窗口内忽略所有 AADEnemyCharacter 的移动碰撞，可用于穿过目标的攻击。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ActionDemo|MotionWarping")
	bool bIgnoreEnemyCollision = false;

protected:
	virtual URootMotionModifier* AddRootMotionModifier_Implementation(
		UMotionWarpingComponent* MotionWarpingComp,
		const UAnimSequenceBase* Animation,
		float StartTime,
		float EndTime) const override;

	UFUNCTION()
	void HandleModifierActivated(UMotionWarpingComponent* MotionWarpingComp, URootMotionModifier* Modifier);

	UFUNCTION()
	void HandleModifierUpdated(UMotionWarpingComponent* MotionWarpingComp, URootMotionModifier* Modifier);

	UFUNCTION()
	void HandleModifierDeactivated(UMotionWarpingComponent* MotionWarpingComp, URootMotionModifier* Modifier);
};
