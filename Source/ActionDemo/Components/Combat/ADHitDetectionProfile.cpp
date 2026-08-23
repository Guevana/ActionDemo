#include "Components/Combat/ADHitDetectionProfile.h"

#include "Core/Tags/ADGameplayTags.h"

UADHitDetectionProfile::UADHitDetectionProfile()
{
	// Profile 默认沿用当前标准命中事件，资产可显式覆盖为其他命中语义。
	HitEventTag = ADGameplayTags::Event_Hit_Confirm;
}
