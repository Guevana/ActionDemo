#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Attributes/ADBaseAttributeSet.h"
#include "ADEnemyAttributeSet.generated.h"

/**
 * 敌人专用属性集。
 * 当前只继承基础属性，后续敌人独有属性放在这里。
 */
UCLASS()
class ACTIONDEMO_API UADEnemyAttributeSet : public UADBaseAttributeSet
{
	GENERATED_BODY()

public:
	UADEnemyAttributeSet();
};
