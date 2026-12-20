#include "Components/VFX/ADCombatVFXProfile.h"

#include "Misc/DataValidation.h"
#include "NiagaraSystem.h"

const FADCombatVFXEvent* UADCombatVFXProfile::FindEvent(const FName EventId) const
{
	return Events.FindByPredicate([EventId](const FADCombatVFXEvent& Event) { return Event.EventId == EventId; });
}

#if WITH_EDITOR
EDataValidationResult UADCombatVFXProfile::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	TSet<FName> SeenIds;
	for (int32 Index = 0; Index < Events.Num(); ++Index)
	{
		const FADCombatVFXEvent& Event = Events[Index];
		if (Event.EventId.IsNone() || SeenIds.Contains(Event.EventId) || Event.NiagaraSystem == nullptr)
		{
			Context.AddError(FText::Format(NSLOCTEXT("ActionDemo", "InvalidVFXEvent", "VFX 事件 #{0} 的 EventId 重复/为空或 NiagaraSystem 为空。"), FText::AsNumber(Index)));
			Result = EDataValidationResult::Invalid;
		}
		SeenIds.Add(Event.EventId);
		const bool bSocketSpawnMode = Event.SpawnMode == EADCombatVFXSpawnMode::Attached || Event.SpawnMode == EADCombatVFXSpawnMode::AtSocketSnapshot;
		if (bSocketSpawnMode && Event.AttachSocketName.IsNone())
		{
			Context.AddError(FText::Format(NSLOCTEXT("ActionDemo", "MissingVFXSocket", "VFX 事件 {0} 使用 Socket 生成模式但未配置 Socket。"), FText::FromName(Event.EventId)));
			Result = EDataValidationResult::Invalid;
		}
		if (!bSocketSpawnMode && !Event.AttachComponentTag.IsNone())
		{
			Context.AddError(FText::Format(NSLOCTEXT("ActionDemo", "UnexpectedVFXComponentTag", "VFX 事件 {0} 仅可在 Socket 生成模式中配置组件 Tag。"), FText::FromName(Event.EventId)));
			Result = EDataValidationResult::Invalid;
		}
		const bool bHitKind = Event.EventKind == EADCombatVFXEventKind::Hit;
		const bool bHitSpawnMode = Event.SpawnMode == EADCombatVFXSpawnMode::AtHitLocation;
		if (bHitKind != bHitSpawnMode)
		{
			Context.AddError(NSLOCTEXT("ActionDemo", "InvalidVFXHitMode", "仅 Hit VFX 可使用命中位置模式，且 Hit 必须使用该模式。"));
			Result = EDataValidationResult::Invalid;
		}
		if (!bSocketSpawnMode && !Event.AttachSocketName.IsNone())
		{
			Context.AddError(FText::Format(NSLOCTEXT("ActionDemo", "UnexpectedVFXSocket", "VFX 事件 {0} 仅可在 Socket 生成模式中配置 Socket。"), FText::FromName(Event.EventId)));
			Result = EDataValidationResult::Invalid;
		}
		if (Event.MakeRelativeTransform().ContainsNaN())
		{
			Context.AddError(FText::Format(NSLOCTEXT("ActionDemo", "InvalidVFXRelativeTransform", "VFX 事件 {0} 的相对位置、旋转或缩放包含无效数值。"), FText::FromName(Event.EventId)));
			Result = EDataValidationResult::Invalid;
		}

		TSet<FName> SeenParameterNames;
		for (const FADCombatVFXUserParameter& Parameter : Event.UserParameters)
		{
			const FString ParameterName = Parameter.ParameterName.ToString();
			if (Parameter.ParameterName.IsNone() || !ParameterName.StartsWith(TEXT("User.")) || SeenParameterNames.Contains(Parameter.ParameterName))
			{
				Context.AddError(FText::Format(NSLOCTEXT("ActionDemo", "InvalidVFXUserParameterName", "VFX 事件 {0} 的 Niagara 用户参数名为空、重复或不在 User. 命名空间。"), FText::FromName(Event.EventId)));
				Result = EDataValidationResult::Invalid;
			}
			SeenParameterNames.Add(Parameter.ParameterName);

			const bool bInvalidFloat = Parameter.Type == EADCombatVFXUserParameterType::Float && !FMath::IsFinite(Parameter.FloatValue);
			const bool bInvalidVector = Parameter.Type == EADCombatVFXUserParameterType::Vector && Parameter.VectorValue.ContainsNaN();
			const bool bInvalidColor = Parameter.Type == EADCombatVFXUserParameterType::LinearColor
				&& (!FMath::IsFinite(Parameter.LinearColorValue.R) || !FMath::IsFinite(Parameter.LinearColorValue.G)
					|| !FMath::IsFinite(Parameter.LinearColorValue.B) || !FMath::IsFinite(Parameter.LinearColorValue.A));
			const bool bInvalidObject = Parameter.Type == EADCombatVFXUserParameterType::Object && Parameter.ObjectValue == nullptr;
			if (bInvalidFloat || bInvalidVector || bInvalidColor || bInvalidObject)
			{
				Context.AddError(FText::Format(NSLOCTEXT("ActionDemo", "InvalidVFXUserParameterValue", "VFX 事件 {0} 的 Niagara 用户参数值无效。"), FText::FromName(Event.EventId)));
				Result = EDataValidationResult::Invalid;
			}
		}
	}
	return Result == EDataValidationResult::Invalid ? Result : EDataValidationResult::Valid;
}
#endif
