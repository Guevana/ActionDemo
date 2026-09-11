#pragma once
#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "ADEnemyAnimInstance.generated.h"

/** 强敌动画只观察移动和受击组件，不持有战斗规则。 */
UCLASS(Transient, Blueprintable)
class ACTIONDEMO_API UADEnemyAnimInstance : public UAnimInstance
{
	GENERATED_BODY()
public:
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	UPROPERTY(BlueprintReadOnly, Category="Enemy") float MoveForward = 0.f;
	UPROPERTY(BlueprintReadOnly, Category="Enemy") float MoveRight = 0.f;
	UPROPERTY(BlueprintReadOnly, Category="Enemy") float Speed = 0.f;
	UPROPERTY(BlueprintReadOnly, Category="Enemy") float ArmorHitTime = 0.f;
	UPROPERTY(BlueprintReadOnly, Category="Enemy") float ArmorHitWeight = 0.f;
	UPROPERTY(BlueprintReadOnly, Category="Enemy") bool bDead = false;
};
