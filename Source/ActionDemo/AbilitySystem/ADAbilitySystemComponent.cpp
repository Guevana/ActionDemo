#include "AbilitySystem/ADAbilitySystemComponent.h"
#include "Core/ADLog.h"

#include "AbilitySystem/Abilities/ADGameplayAbility.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_AerialAttackBase.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_AttackBase.h"
#include "Character/Base/ADCharacterBase.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Components/Combat/ADAerialCombatComponent.h"
#include "GameplayAbilitySpec.h"

FADAbilityAvailabilityResult UADAbilitySystemComponent::QueryAbilityAvailabilityByActionTag(
	const FGameplayTag ActionTag) const
{
	FADAbilityAvailabilityResult Result;
	Result.ActionTag = ActionTag;
	if (!ActionTag.IsValid() || AbilityActorInfo == nullptr)
	{
		return Result;
	}

	bool bCapturedFirstFailure = false;
	for (const FGameplayAbilitySpec& AbilitySpec : GetActivatableAbilities())
	{
		const UADGameplayAbility* AbilityCDO = Cast<UADGameplayAbility>(AbilitySpec.Ability);
		if (AbilityCDO == nullptr || !AbilityCDO->AbilityTag.MatchesTagExact(ActionTag))
		{
			continue;
		}

		Result.bIsGranted = true;
		Result.bIsActive |= AbilitySpec.IsActive();

		FGameplayTagContainer ActivationRelevantTags;
		if (!AbilitySpec.Ability->CanActivateAbility(
			AbilitySpec.Handle, AbilityActorInfo.Get(), nullptr, nullptr, &ActivationRelevantTags))
		{
			// 引擎原生 CanActivateAbility 也会检查 Cost/Cooldown；独立执行同源 Commit 预检，
			// 让 UI 能把纯机制/标签拒绝与资源/冷却拒绝稳定分层，同时保持查询无副作用。
			FGameplayTagContainer CommitRelevantTags;
			const bool bCommitPasses = AbilityCDO->CanCommitAbility(
				AbilitySpec.Handle, AbilityActorInfo.Get(), &CommitRelevantTags);
			Result.bPassesCommit |= bCommitPasses;
			if (!bCapturedFirstFailure)
			{
				Result.FailureStage = bCommitPasses
					? EADAbilityAvailabilityFailureStage::ActivationRejected
					: EADAbilityAvailabilityFailureStage::CommitRejected;
				Result.RelevantTags = MoveTemp(ActivationRelevantTags);
				Result.RelevantTags.AppendTags(CommitRelevantTags);
				bCapturedFirstFailure = true;
			}
			continue;
		}

		Result.bPassesActivation = true;
		FGameplayTagContainer CommitRelevantTags;
		if (!AbilityCDO->CanCommitAbility(AbilitySpec.Handle, AbilityActorInfo.Get(), &CommitRelevantTags))
		{
			if (!bCapturedFirstFailure)
			{
				Result.FailureStage = EADAbilityAvailabilityFailureStage::CommitRejected;
				Result.RelevantTags = MoveTemp(CommitRelevantTags);
				bCapturedFirstFailure = true;
			}
			continue;
		}

		Result.bPassesCommit = true;
		Result.bMechanicallyAvailable = true;
		Result.FailureStage = EADAbilityAvailabilityFailureStage::None;
		Result.RelevantTags.Reset();
		return Result;
	}

	if (!Result.bIsGranted)
	{
		Result.FailureStage = EADAbilityAvailabilityFailureStage::NotGranted;
	}
	return Result;
}

bool UADAbilitySystemComponent::TryActivateAbilityByInputTag(const FGameplayTag& InputTag, bool bHighPriorityCancelInput)
{
	if (!InputTag.IsValid())
	{
		return false;
	}

	return TryActivateFirstMatchingSpec(
		[&InputTag](const UADGameplayAbility& Ability) { return Ability.InputTag.MatchesTagExact(InputTag); },
		InputTag,
		bHighPriorityCancelInput,
		/*bCancelWhenActiveAndRepeatable=*/true);
}

bool UADAbilitySystemComponent::TryActivateGrantedAbilityByActionTag(
	const FGameplayTag& ActionTag,
	const FGameplayTag& SourceInputTag,
	bool bHighPriorityCancelInput)
{
	return TryActivateGrantedAbilityByActionTagDetailed(ActionTag, SourceInputTag, bHighPriorityCancelInput).bSucceeded;
}

FADCombatAbilityExecutionResult UADAbilitySystemComponent::TryActivateGrantedAbilityByActionTagDetailed(
	const FGameplayTag& ActionTag,
	const FGameplayTag& SourceInputTag,
	const bool bHighPriorityCancelInput)
{
	if (!ActionTag.IsValid())
	{
		return FADCombatAbilityExecutionResult::Failure(
			EADCombatAbilityFailureReason::InvalidRequest,
			TEXT("ActionTag is invalid."));
	}

	FADCombatAbilityExecutionResult Result;
	TryActivateFirstMatchingSpec(
		[&ActionTag](const UADGameplayAbility& Ability) { return Ability.AbilityTag.MatchesTagExact(ActionTag); },
		SourceInputTag,
		bHighPriorityCancelInput,
		/*bCancelWhenActiveAndRepeatable=*/false,
		&Result);
	return Result;
}

FString UADAbilitySystemComponent::GetAttackRuntimeDiagnosticByActionTag(const FGameplayTag& ActionTag) const
{
	for (const FGameplayAbilitySpec& AbilitySpec : GetActivatableAbilities())
	{
		const UADGameplayAbility_AttackBase* AttackCDO = Cast<UADGameplayAbility_AttackBase>(AbilitySpec.Ability);
		if (AttackCDO == nullptr || !AttackCDO->AbilityTag.MatchesTagExact(ActionTag))
		{
			continue;
		}

		const UADGameplayAbility_AttackBase* AttackInstance = Cast<UADGameplayAbility_AttackBase>(AbilitySpec.GetPrimaryInstance());
		return AttackInstance != nullptr ? AttackInstance->GetRuntimeDiagnostic() : FString();
	}
	return FString();
}

bool UADAbilitySystemComponent::TryActivateFirstMatchingSpec(
	TFunctionRef<bool(const UADGameplayAbility&)> Predicate,
	const FGameplayTag& SourceInputTag,
	bool bHighPriorityCancelInput,
	bool bCancelWhenActiveAndRepeatable,
	FADCombatAbilityExecutionResult* OutResult)
{
	bool bFoundMatchingAbility = false;
	FADCombatAbilityExecutionResult LastFailure = FADCombatAbilityExecutionResult::Failure(
		EADCombatAbilityFailureReason::AbilityNotGranted,
		TEXT("No granted UADGameplayAbility matches the requested tag."));

	for (FGameplayAbilitySpec& AbilitySpec : GetActivatableAbilities())
	{
		const UADGameplayAbility* AbilityCDO = Cast<UADGameplayAbility>(AbilitySpec.Ability);
		if (AbilityCDO == nullptr || !Predicate(*AbilityCDO))
		{
			continue;
		}
		bFoundMatchingAbility = true;

		if (bCancelWhenActiveAndRepeatable && AbilitySpec.IsActive() && AbilityCDO->bCancelAbilityOnRepeatedInput)
		{
			CancelAbilityHandle(AbilitySpec.Handle);
			if (OutResult != nullptr)
			{
				*OutResult = FADCombatAbilityExecutionResult::Success();
			}
			return true;
		}

		if (TryActivateAbilitySpecWithCancelCheck(AbilitySpec, SourceInputTag, bHighPriorityCancelInput, &LastFailure))
		{
			if (OutResult != nullptr)
			{
				*OutResult = FADCombatAbilityExecutionResult::Success();
			}
			return true;
		}
	}

	if (OutResult != nullptr)
	{
		*OutResult = MoveTemp(LastFailure);
		if (!bFoundMatchingAbility)
		{
			OutResult->Detail = TEXT("No granted UADGameplayAbility matches the requested ActionTag.");
		}
	}
	return false;
}

bool UADAbilitySystemComponent::TryActivateAbilitySpecWithCancelCheck(
	FGameplayAbilitySpec& AbilitySpec,
	const FGameplayTag& SourceInputTag,
	bool bHighPriorityCancelInput,
	FADCombatAbilityExecutionResult* OutResult)
{
	auto Fail = [OutResult](const EADCombatAbilityFailureReason Reason, FString&& Detail)
	{
		if (OutResult != nullptr)
		{
			*OutResult = FADCombatAbilityExecutionResult::Failure(Reason, MoveTemp(Detail));
		}
		return false;
	};

	const UADGameplayAbility* AbilityCDO = Cast<UADGameplayAbility>(AbilitySpec.Ability);
	const AADCharacterBase* Character = Cast<AADCharacterBase>(GetAvatarActor());
	UADCombatComponent* CombatComponent = Character != nullptr ? Character->GetCombatComponent() : nullptr;
	UADAerialCombatComponent* AerialComponent = Character != nullptr ? Character->GetAerialCombatComponent() : nullptr;
	const UADGameplayAbility_AerialAttackBase* TargetAerialCDO = Cast<UADGameplayAbility_AerialAttackBase>(AbilityCDO);
	EADAerialResolvedEntry ResolvedAerialEntry = EADAerialResolvedEntry::Denied;

	// 必须先做目标自身的可激活预检，再取消旧动作；否则被空连锁定或标签阻挡的目标会误杀当前攻击。
	FGameplayTagContainer RelevantTags;
	if (AbilitySpec.Ability == nullptr)
	{
		return Fail(EADCombatAbilityFailureReason::InvalidRequest, TEXT("Granted AbilitySpec has no Ability object."));
	}
	if (!AbilitySpec.Ability->CanActivateAbility(AbilitySpec.Handle, AbilityActorInfo.Get(), nullptr, nullptr, &RelevantTags))
	{
		const bool bResult = Fail(
			EADCombatAbilityFailureReason::CanActivateRejected,
			FString::Printf(TEXT("CanActivateAbility rejected %s."), *GetNameSafe(AbilitySpec.Ability)));
		if (OutResult != nullptr)
		{
			OutResult->RelevantTags = MoveTemp(RelevantTags);
		}
		return bResult;
	}

	// Commit 级预检（冷却/消耗等）：先于取消旧动作确认目标 Ability 真能提交，
	// 避免"先取消旧动作、随后 Commit 失败"导致旧动作被白白取消且无法恢复。
	RelevantTags.Reset();
	if (AbilityCDO == nullptr || !AbilityCDO->CanCommitAbility(AbilitySpec.Handle, AbilityActorInfo.Get(), &RelevantTags))
	{
		const bool bResult = Fail(
			EADCombatAbilityFailureReason::CommitCheckRejected,
			FString::Printf(TEXT("Cooldown or cost precheck rejected %s."), *GetNameSafe(AbilitySpec.Ability)));
		if (OutResult != nullptr)
		{
			OutResult->RelevantTags = MoveTemp(RelevantTags);
		}
		return bResult;
	}

	if (TargetAerialCDO != nullptr)
	{
		if (AerialComponent == nullptr)
		{
			return Fail(EADCombatAbilityFailureReason::AerialContextUnavailable, TEXT("Target is an aerial attack but the character has no AerialCombatComponent."));
		}
		ResolvedAerialEntry = AerialComponent->ResolveAerialEntry(
			TargetAerialCDO->GetEntryPolicy(), TargetAerialCDO->GetComboFamilyTag());
		if (ResolvedAerialEntry == EADAerialResolvedEntry::Denied
			|| (ResolvedAerialEntry == EADAerialResolvedEntry::Continue
				&& (CombatComponent == nullptr || !CombatComponent->HasActiveAction())))
		{
			return Fail(
				EADCombatAbilityFailureReason::AerialEntryRejected,
				FString::Printf(TEXT("Aerial entry policy rejected the target. ResolvedEntry=%d HasActiveAction=%s"),
					static_cast<int32>(ResolvedAerialEntry), CombatComponent != nullptr && CombatComponent->HasActiveAction() ? TEXT("true") : TEXT("false")));
		}
	}

	int32 PreparedOutgoingAerialSerial = INDEX_NONE;

	if (CombatComponent != nullptr && CombatComponent->HasActiveAction() && AbilityCDO != nullptr && AbilityCDO->bRequiresActionCancelRule)
	{
		FADCombatCancelRequest CancelRequest;
		CancelRequest.InputTag = SourceInputTag;
		CancelRequest.TargetAbilityClass = AbilitySpec.Ability != nullptr ? AbilitySpec.Ability->GetClass() : nullptr;
		CancelRequest.TargetAbilityTag = AbilityCDO != nullptr ? AbilityCDO->AbilityTag : FGameplayTag();
		CancelRequest.bHighPriority = bHighPriorityCancelInput;

		const FADCombatCancelDecision CancelDecision = CombatComponent->EvaluateCancelRequest(CancelRequest);
		if (!CancelDecision.bCanActivateTarget)
		{
			UE_LOG(
				LogActionDemo,
				Verbose,
				TEXT("[ActionDemo] Ability activation rejected by cancel rule. SourceInput=%s TargetAbility=%s Failure=%d"),
				*SourceInputTag.ToString(),
				*GetNameSafe(AbilitySpec.Ability),
				static_cast<int32>(CancelDecision.FailureReason));
			const bool bResult = Fail(
				EADCombatAbilityFailureReason::CancelRuleRejected,
				FString::Printf(TEXT("CurrentAction=%s Elapsed=%.3fs ActiveWindows=[%s]"),
					*CombatComponent->GetCombatSnapshot().CurrentActionTag.ToString(),
					CombatComponent->GetCombatSnapshot().ActionElapsedTime,
					*CombatComponent->GetCombatSnapshot().ActiveCancelWindowTags.ToStringSimple()));
			if (OutResult != nullptr)
			{
				OutResult->CancelFailureReason = CancelDecision.FailureReason;
			}
			return bResult;
		}

		if (CancelDecision.bShouldCancelCurrentAction)
		{
			if (TargetAerialCDO != nullptr
				&& ResolvedAerialEntry == EADAerialResolvedEntry::Continue
				&& AerialComponent != nullptr)
			{
				PreparedOutgoingAerialSerial = AerialComponent->GetSnapshot().ActiveActionSerial;
				if (!AerialComponent->PrepareAerialHandoff(
					PreparedOutgoingAerialSerial,
					TargetAerialCDO->GetComboFamilyTag()))
				{
					return Fail(EADCombatAbilityFailureReason::AerialHandoffRejected, TEXT("PrepareAerialHandoff rejected the outgoing aerial action."));
				}
			}

			CombatComponent->SetPendingCancelBlendOutOverride(CancelDecision.MatchedRule.OverrideCancelMontageBlendOutTime);
			CancelActiveAttackAbilities();
		}
	}

	const bool bActivated = TryActivateAbility(AbilitySpec.Handle);
	if (bActivated && !AbilitySpec.IsActive())
	{
		if (const UADGameplayAbility_AttackBase* AttackInstance = Cast<UADGameplayAbility_AttackBase>(AbilitySpec.GetPrimaryInstance()))
		{
			if (!AttackInstance->GetRuntimeDiagnostic().IsEmpty())
			{
				return Fail(EADCombatAbilityFailureReason::AttackActivationFailed, FString(AttackInstance->GetRuntimeDiagnostic()));
			}
		}
	}
	if (!bActivated && PreparedOutgoingAerialSerial != INDEX_NONE && AerialComponent != nullptr)
	{
		AerialComponent->AbortAerialHandoff(PreparedOutgoingAerialSerial);
	}
	if (!bActivated)
	{
		return Fail(EADCombatAbilityFailureReason::EngineActivationRejected, FString::Printf(TEXT("TryActivateAbility rejected %s after project prechecks passed."), *GetNameSafe(AbilitySpec.Ability)));
	}
	if (OutResult != nullptr)
	{
		*OutResult = FADCombatAbilityExecutionResult::Success();
	}
	return bActivated;
}

bool UADAbilitySystemComponent::CancelActiveAttackAbilities()
{
	TArray<FGameplayAbilitySpecHandle> AttackAbilityHandlesToCancel;

	for (const FGameplayAbilitySpec& AbilitySpec : GetActivatableAbilities())
	{
		if (!AbilitySpec.IsActive() || AbilitySpec.Ability == nullptr || !AbilitySpec.Ability->IsA(UADGameplayAbility_AttackBase::StaticClass()))
		{
			continue;
		}

		AttackAbilityHandlesToCancel.Add(AbilitySpec.Handle);
	}

	for (const FGameplayAbilitySpecHandle& AbilityHandle : AttackAbilityHandlesToCancel)
	{
		CancelAbilityHandle(AbilityHandle);
	}

	return !AttackAbilityHandlesToCancel.IsEmpty();
}

bool UADAbilitySystemComponent::CancelAbilityByInputTag(const FGameplayTag& InputTag)
{
	if (!InputTag.IsValid())
	{
		return false;
	}

	TArray<FGameplayAbilitySpecHandle> AbilityHandlesToCancel;

	for (const FGameplayAbilitySpec& AbilitySpec : GetActivatableAbilities())
	{
		const UADGameplayAbility* AbilityCDO = Cast<UADGameplayAbility>(AbilitySpec.Ability);
		if (!AbilitySpec.IsActive() || AbilityCDO == nullptr || !AbilityCDO->InputTag.MatchesTagExact(InputTag))
		{
			continue;
		}

		AbilityHandlesToCancel.Add(AbilitySpec.Handle);
	}

	for (const FGameplayAbilitySpecHandle& AbilityHandle : AbilityHandlesToCancel)
	{
		CancelAbilityHandle(AbilityHandle);
	}

	return !AbilityHandlesToCancel.IsEmpty();
}
