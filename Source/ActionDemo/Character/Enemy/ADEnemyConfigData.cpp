#include "Character/Enemy/ADEnemyConfigData.h"
#include "Misc/DataValidation.h"

#if WITH_EDITOR
EDataValidationResult UADEnemyConfigData::IsDataValid(FDataValidationContext& Context) const
{
	Super::IsDataValid(Context);
	TSet<FGameplayTag> Tags;
	for (const auto& Attack : Attacks)
	{
		if (!Attack.ActionTag.IsValid() || Tags.Contains(Attack.ActionTag)
			|| !FMath::IsFinite(Attack.MinDistance) || !FMath::IsFinite(Attack.MaxDistance)
			|| !FMath::IsFinite(Attack.Weight) || !FMath::IsFinite(Attack.Cooldown)
			|| Attack.MinDistance < 0.f || Attack.MaxDistance <= Attack.MinDistance
			|| Attack.Weight <= 0.f || Attack.Cooldown < 0.f)
			Context.AddError(FText::FromString(TEXT("Enemy attack options require unique valid tags, finite ordered distances and positive weights.")));
		Tags.Add(Attack.ActionTag);
	}
	for (float Value : {TargetMemoryDuration, MaxAttackHeightDifference, CloseDistance, ObserveMinDistance, ObserveMaxDistance,
		ApproachDistance, WalkSpeed, ChaseSpeed, TurnSpeed, FacingTolerance, MoveRetryDelay})
		if (!FMath::IsFinite(Value) || Value <= 0.f)
			Context.AddError(FText::FromString(TEXT("Enemy tactics parameters must be finite and positive.")));
	if (ObserveMaxDistance < ObserveMinDistance || ApproachDistance <= CloseDistance || FacingTolerance > 180.f)
		Context.AddError(FText::FromString(TEXT("Enemy tactics distance/facing ranges are invalid.")));
	return Context.GetNumErrors() ? EDataValidationResult::Invalid : EDataValidationResult::Valid;
}
#endif
