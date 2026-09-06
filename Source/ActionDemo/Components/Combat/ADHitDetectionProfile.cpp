#include "Components/Combat/ADHitDetectionProfile.h"

#include "Core/Tags/ADGameplayTags.h"
#include "Misc/DataValidation.h"

UADHitDetectionProfile::UADHitDetectionProfile()
{
	// Profile 默认沿用当前标准命中事件，资产可显式覆盖为其他命中语义。
	HitEventTag = ADGameplayTags::Event_Hit_Confirm;
}

#if WITH_EDITOR
EDataValidationResult UADHitDetectionProfile::IsDataValid(FDataValidationContext& Context) const
{
	const auto Result = Super::IsDataValid(Context);
	if (!HitStop.IsValid())
	{
		Context.AddError(NSLOCTEXT("ActionDemo", "InvalidHitStop", "卡肉倍率必须为有限值 [0.01, 1]，时长必须为有限值 [0, 0.2] 秒。"));
		return EDataValidationResult::Invalid;
	}
	return Result == EDataValidationResult::Invalid ? Result : EDataValidationResult::Valid;
}
#endif
