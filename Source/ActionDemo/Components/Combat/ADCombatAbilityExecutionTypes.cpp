#include "Components/Combat/ADCombatAbilityExecutionTypes.h"

FADCombatAbilityExecutionResult FADCombatAbilityExecutionResult::Success()
{
	FADCombatAbilityExecutionResult Result;
	Result.bSucceeded = true;
	return Result;
}

FADCombatAbilityExecutionResult FADCombatAbilityExecutionResult::Failure(
	const EADCombatAbilityFailureReason Reason,
	FString&& InDetail)
{
	FADCombatAbilityExecutionResult Result;
	Result.FailureReason = Reason;
	Result.Detail = MoveTemp(InDetail);
	return Result;
}

FString FADCombatAbilityExecutionResult::ToDebugString() const
{
	if (bSucceeded)
	{
		return TEXT("Succeeded");
	}

	FString Result = FString::Printf(TEXT("%s: %s"), LexToString(FailureReason), *Detail);
	if (CancelFailureReason != EADCancelFailureReason::None)
	{
		Result += FString::Printf(
			TEXT(" CancelFailure=%s"),
			*UEnum::GetValueAsString(CancelFailureReason));
	}
	if (!RelevantTags.IsEmpty())
	{
		Result += FString::Printf(TEXT(" RelevantTags=[%s]"), *RelevantTags.ToStringSimple());
	}
	return Result;
}

const TCHAR* LexToString(const EADCombatAbilityFailureReason Reason)
{
	switch (Reason)
	{
	case EADCombatAbilityFailureReason::None: return TEXT("None");
	case EADCombatAbilityFailureReason::InvalidRequest: return TEXT("InvalidRequest");
	case EADCombatAbilityFailureReason::MissingAbilitySystem: return TEXT("MissingAbilitySystem");
	case EADCombatAbilityFailureReason::BufferedInputUnavailable: return TEXT("BufferedInputUnavailable");
	case EADCombatAbilityFailureReason::AbilityNotGranted: return TEXT("AbilityNotGranted");
	case EADCombatAbilityFailureReason::CanActivateRejected: return TEXT("CanActivateRejected");
	case EADCombatAbilityFailureReason::CommitCheckRejected: return TEXT("CommitCheckRejected");
	case EADCombatAbilityFailureReason::AerialContextUnavailable: return TEXT("AerialContextUnavailable");
	case EADCombatAbilityFailureReason::AerialEntryRejected: return TEXT("AerialEntryRejected");
	case EADCombatAbilityFailureReason::CancelRuleRejected: return TEXT("CancelRuleRejected");
	case EADCombatAbilityFailureReason::AerialHandoffRejected: return TEXT("AerialHandoffRejected");
	case EADCombatAbilityFailureReason::EngineActivationRejected: return TEXT("EngineActivationRejected");
	case EADCombatAbilityFailureReason::AttackActivationFailed: return TEXT("AttackActivationFailed");
	case EADCombatAbilityFailureReason::BufferedInputConsumeFailed: return TEXT("BufferedInputConsumeFailed");
	default: return TEXT("Unknown");
	}
}
