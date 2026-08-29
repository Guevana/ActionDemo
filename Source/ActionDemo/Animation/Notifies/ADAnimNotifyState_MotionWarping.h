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

	/** 沿攻击者指向冻结攻击目标的方向偏移，单位 cm；正值位于目标前方，负值可用于穿过目标。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ActionDemo|MotionWarping|Target")
	float WarpTargetForwardOffset = 0.0f;

	/** 沿攻击者面向冻结攻击目标时的右方向偏移，单位 cm。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ActionDemo|MotionWarping|Target")
	float WarpTargetRightOffset = 0.0f;

	/** 世界 Up 方向的偏移，单位 cm。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ActionDemo|MotionWarping|Target")
	float WarpTargetUpOffset = 0.0f;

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

private:
	void UpdateWarpTargetFromCurrentAttack(UMotionWarpingComponent* MotionWarpingComp, URootMotionModifier* Modifier) const;
};
