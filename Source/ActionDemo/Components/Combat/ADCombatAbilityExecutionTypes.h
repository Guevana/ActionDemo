#pragma once

#include "CoreMinimal.h"
#include "Components/Combat/ADCombatCancelTypes.h"
#include "GameplayTagContainer.h"

/** 战斗 Ability 执行边界的结构化结果，供 StateTree 将 GAS 拒绝原因写入 Trace。 */
enum class EADCombatAbilityFailureReason : uint8
{
	None,
	InvalidRequest,
	MissingAbilitySystem,
	BufferedInputUnavailable,
	AbilityNotGranted,
	CanActivateRejected,
	CommitCheckRejected,
	AerialContextUnavailable,
	AerialEntryRejected,
	CancelRuleRejected,
	AerialHandoffRejected,
	EngineActivationRejected,
	AttackActivationFailed,
	BufferedInputConsumeFailed
};

struct ACTIONDEMO_API FADCombatAbilityExecutionResult
{
	bool bSucceeded = false;
	EADCombatAbilityFailureReason FailureReason = EADCombatAbilityFailureReason::None;
	EADCancelFailureReason CancelFailureReason = EADCancelFailureReason::None;
	FGameplayTagContainer RelevantTags;
	FString Detail;

	static FADCombatAbilityExecutionResult Success();
	static FADCombatAbilityExecutionResult Failure(EADCombatAbilityFailureReason Reason, FString&& InDetail);
	FString ToDebugString() const;
};

ACTIONDEMO_API const TCHAR* LexToString(EADCombatAbilityFailureReason Reason);
