#include "Components/Combat/ADCombatComponent.h"
#include "Components/Combat/ADCombatTimeComponent.h"
#include "Core/ADLog.h"
#include "Components/Combat/ADDefenseComponent.h"
#include "Components/Combat/ADAttackPredictionComponent.h"

#include "AbilitySystem/ADAbilitySystemComponent.h"
#include "AbilitySystem/Abilities/ADGameplayAbility.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_AttackBase.h"
#include "AbilitySystem/Data/ADCombatActionData.h"
#include "Animation/AnimInstance.h"
#include "Character/Base/ADCharacterBase.h"
#include "Components/Combat/ADHitDetectionComponent.h"
#include "Components/Input/ADAbilityQueueComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/Tags/ADGameplayTags.h"
#include "GameFramework/Actor.h"
#include "AbilitySystemBlueprintLibrary.h"

UADCombatComponent::UADCombatComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

int32 UADCombatComponent::NotifyActionStartedWithContext(
	const FGameplayTag& ActionTag,
	TSubclassOf<UGameplayAbility> AbilityClass,
	AADCharacterBase* AttackTargetCharacter)
{
	if (AADCharacterBase* Character = Cast<AADCharacterBase>(GetOwner()))
	{
		if (UADHitDetectionComponent* HitDetectionComponent = Character->GetHitDetectionComponent())
		{
			HitDetectionComponent->ResetHitWindows();
			Character->GetAttackPredictionComponent()->ResetPrediction();
		}
	}
	if (auto* Character = Cast<AADCharacterBase>(GetOwner())) Character->GetCombatTimeComponent()->ClearAttackerRequests(CurrentActionSerial);
	CurrentActionTag = ActionTag;
	CurrentActionSerial = ++NextActionSerial;
	CurrentActionAbilityClass = AbilityClass;
	CurrentActionTargetCharacter = AttackTargetCharacter;
	CurrentActionStartTime = (Cast<AADCharacterBase>(GetOwner()) ? Cast<AADCharacterBase>(GetOwner())->GetCombatTimeComponent()->GetCharacterTimeSeconds() : -1.0);
	LastCompletedActionTag = FGameplayTag();
	LastCompletedActionSerial = INDEX_NONE;
	LastCompletedActionAbilityClass = nullptr;
	ResetCancelWindowState();
	if (auto* Character = Cast<AADCharacterBase>(GetOwner()))
	{
	 const auto* Attack = AbilityClass ? Cast<UADGameplayAbility_AttackBase>(AbilityClass->GetDefaultObject()) : nullptr;
	 Character->GetAttackPredictionComponent()->BeginAttack(Attack && Attack->ActionData ? Attack->ActionData->AttackPredictionData.Get() : nullptr, CurrentActionSerial);
	}

	return CurrentActionSerial;
}

void UADCombatComponent::NotifyActionEndedByContext(const FGameplayTag& ActionTag, int32 ActionSerial)
{
	if (!ActionTag.IsValid())
	{
		return;
	}

	if (!IsCurrentActionContext(ActionTag, ActionSerial))
	{
		UE_LOG(
			LogActionDemo,
			Verbose,
			TEXT("[ActionDemo] Ignore stale action end. EndedAction=%s EndedSerial=%d CurrentAction=%s CurrentSerial=%d"),
			*ActionTag.ToString(),
			ActionSerial,
			*CurrentActionTag.ToString(),
			CurrentActionSerial);
		return;
	}

	LastCompletedActionTag = CurrentActionTag;
	LastCompletedActionSerial = CurrentActionSerial;
	LastCompletedActionAbilityClass = CurrentActionAbilityClass;
	OnCombatActionEnded.Broadcast(CurrentActionTag, CurrentActionSerial);
	if (auto* Character = Cast<AADCharacterBase>(GetOwner())) Character->GetCombatTimeComponent()->ClearAttackerRequests(CurrentActionSerial);
	CurrentActionTag = FGameplayTag();
	CurrentActionSerial = INDEX_NONE;
	CurrentActionAbilityClass = nullptr;
	CurrentActionTargetCharacter = nullptr;
	CurrentActionStartTime = -1.0f;
	if (AADCharacterBase* Character = Cast<AADCharacterBase>(GetOwner()))
	{
		if (UADHitDetectionComponent* HitDetectionComponent = Character->GetHitDetectionComponent())
		{
			HitDetectionComponent->ResetHitWindows();
			Character->GetAttackPredictionComponent()->ResetPrediction();
		}
	}
	ResetCancelWindowState();
}

bool UADCombatComponent::IsCurrentActionContext(const FGameplayTag& ActionTag, int32 ActionSerial) const
{
	return GetCombatSnapshot().MatchesActiveAction(ActionTag, ActionSerial);
}

FADCombatSnapshot UADCombatComponent::GetCombatSnapshot() const
{
	FADCombatSnapshot Snapshot;
	Snapshot.CurrentActionTag = CurrentActionTag;
	Snapshot.CurrentActionSerial = CurrentActionSerial;
	Snapshot.CurrentActionAbilityClass = CurrentActionAbilityClass;
	Snapshot.LastCompletedActionTag = LastCompletedActionTag;
	Snapshot.LastCompletedActionSerial = LastCompletedActionSerial;
	Snapshot.LastCompletedActionAbilityClass = LastCompletedActionAbilityClass;
	Snapshot.ActiveCancelWindowTags = ActiveCancelWindowTags;
	Snapshot.bHasActiveAction = CurrentActionTag.IsValid();
	Snapshot.bInComboWindow = bInComboWindow;
	Snapshot.bInActionCancelWindow = bInActionCancelWindow;

	const double CurrentTime = (Cast<AADCharacterBase>(GetOwner()) ? Cast<AADCharacterBase>(GetOwner())->GetCombatTimeComponent()->GetCharacterTimeSeconds() : -1.0);
	Snapshot.ActionElapsedTime = CurrentActionStartTime >= 0.0f && CurrentTime >= 0.0f
		? static_cast<float>(FMath::Max(0.0, CurrentTime - CurrentActionStartTime))
		: 0.0f;
	return Snapshot;
}

bool UADCombatComponent::TryExecuteCombatAbility(
	const FGameplayTag& ActionTag,
	const FGameplayTag& SourceInputTag,
	bool bHighPriorityCancelInput)
{
	return TryExecuteCombatAbilityDetailed(ActionTag, SourceInputTag, bHighPriorityCancelInput).bSucceeded;
}

FADCombatAbilityExecutionResult UADCombatComponent::TryExecuteCombatAbilityDetailed(
	const FGameplayTag& ActionTag,
	const FGameplayTag& SourceInputTag,
	const bool bHighPriorityCancelInput)
{
	const AADCharacterBase* Character = Cast<AADCharacterBase>(GetOwner());
	if (!ActionTag.IsValid())
	{
		return FADCombatAbilityExecutionResult::Failure(
			EADCombatAbilityFailureReason::InvalidRequest,
			TEXT("CombatComponent received an invalid ActionTag."));
	}
	if (Character == nullptr || Character->GetADAbilitySystemComponent() == nullptr)
	{
		return FADCombatAbilityExecutionResult::Failure(
			EADCombatAbilityFailureReason::MissingAbilitySystem,
			FString::Printf(TEXT("Owner=%s Character=%s ASC=%s"), *GetNameSafe(GetOwner()),
				Character != nullptr ? TEXT("valid") : TEXT("null"),
				Character != nullptr && Character->GetADAbilitySystemComponent() != nullptr ? TEXT("valid") : TEXT("null")));
	}

	FGameplayTag ResolvedInputTag = SourceInputTag;
	bool bResolvedHighPriority = bHighPriorityCancelInput;
	UADAbilityQueueComponent* AbilityQueue = nullptr;
	FADBufferedInputSnapshot BufferedInputSnapshot;
	if (SourceInputTag.IsValid())
	{
		AbilityQueue = Character->GetAbilityQueueComponent();
		if (AbilityQueue == nullptr || !AbilityQueue->PeekFreshBufferedInput(BufferedInputSnapshot) ||
			!BufferedInputSnapshot.InputTag.MatchesTagExact(SourceInputTag))
		{
			return FADCombatAbilityExecutionResult::Failure(
				EADCombatAbilityFailureReason::BufferedInputUnavailable,
				FString::Printf(TEXT("RequestedInput=%s Queue=%s HasFreshInput=%s BufferedInput=%s"),
					*SourceInputTag.ToString(), AbilityQueue != nullptr ? TEXT("valid") : TEXT("null"),
					BufferedInputSnapshot.IsValid() ? TEXT("true") : TEXT("false"),
					*BufferedInputSnapshot.InputTag.ToString()));
		}
		bResolvedHighPriority = BufferedInputSnapshot.bHighPriority;
	}

	FADCombatAbilityExecutionResult ActivationResult = Character->GetADAbilitySystemComponent()->TryActivateGrantedAbilityByActionTagDetailed(
		ActionTag, ResolvedInputTag, bResolvedHighPriority);
	if (!ActivationResult.bSucceeded)
	{
		return ActivationResult;
	}

	if (AbilityQueue != nullptr)
	{
		if (!AbilityQueue->ConsumeBufferedInputIfRevisionMatches(BufferedInputSnapshot))
		{
			// 激活期间的重入输入属于下一次意图，不能因本次动作成功而被误清。
			UE_LOG(LogActionDemo, Verbose,
				TEXT("[ActionDemo] Ability activated while buffered input advanced. Preserve newer input. RequestedInput=%s Revision=%llu"),
				*SourceInputTag.ToString(), BufferedInputSnapshot.Revision);
		}
	}

	return FADCombatAbilityExecutionResult::Success();
}

void UADCombatComponent::BeginComboWindowFromNotify(UAnimSequenceBase* SourceAnimation, const int32 NotifyInstanceId)
{
	BeginCancelWindowFromNotifyInternal(ADGameplayTags::Window_Combo, SourceAnimation, NotifyInstanceId);
}

void UADCombatComponent::EndComboWindowFromNotify(UAnimSequenceBase* SourceAnimation, const int32 NotifyInstanceId)
{
	EndCancelWindowFromNotifyInternal(ADGameplayTags::Window_Combo, SourceAnimation, NotifyInstanceId);
}

void UADCombatComponent::BeginActionCancelWindowFromNotify(UAnimSequenceBase* SourceAnimation, const int32 NotifyInstanceId)
{
	BeginCancelWindowFromNotifyInternal(ADGameplayTags::Window_Cancel_Action, SourceAnimation, NotifyInstanceId);
}

void UADCombatComponent::EndActionCancelWindowFromNotify(UAnimSequenceBase* SourceAnimation, const int32 NotifyInstanceId)
{
	EndCancelWindowFromNotifyInternal(ADGameplayTags::Window_Cancel_Action, SourceAnimation, NotifyInstanceId);
}

void UADCombatComponent::BeginCancelWindowByTag(FGameplayTag WindowTag)
{
	if (!WindowTag.IsValid())
	{
		return;
	}
	const bool bWasWindowActive = IsCancelWindowActive(WindowTag);
	++ManualCancelWindowCounts.FindOrAdd(WindowTag);
	ActiveCancelWindowTags.AddTag(WindowTag);
	RefreshWindowBooleans();
	SyncCancelWindowTag();
	BroadcastCancelWindowOpenedIfNeeded(WindowTag, bWasWindowActive);
}

void UADCombatComponent::EndCancelWindowByTag(FGameplayTag WindowTag)
{
	int32* Count = ManualCancelWindowCounts.Find(WindowTag);
	if (Count == nullptr)
	{
		return;
	}
	if (--(*Count) <= 0)
	{
		ManualCancelWindowCounts.Remove(WindowTag);
	}
	if (!ManualCancelWindowCounts.Contains(WindowTag) && !CancelWindowNotifyInstances.Contains(WindowTag))
	{
		ActiveCancelWindowTags.RemoveTag(WindowTag);
	}
	RefreshWindowBooleans();
	SyncCancelWindowTag();
}

void UADCombatComponent::BeginCancelWindowFromNotifyInternal(
	FGameplayTag WindowTag,
	UAnimSequenceBase* SourceAnimation,
	const int32 NotifyInstanceId)
{
	if (!WindowTag.IsValid() || NotifyInstanceId == INDEX_NONE)
	{
		return;
	}

	const bool bWasWindowActive = IsCancelWindowActive(WindowTag);
	FCancelWindowNotifyInstance& Instance = CancelWindowNotifyInstances.FindOrAdd(WindowTag).FindOrAdd(NotifyInstanceId);
	if (Instance.RefCount == 0)
	{
		Instance.ActionSerial = CurrentActionSerial;
		Instance.SourceAnimation = TObjectKey<UAnimSequenceBase>(SourceAnimation);
	}
	++Instance.RefCount;
	ActiveCancelWindowTags.AddTag(WindowTag);
	RefreshWindowBooleans();
	SyncCancelWindowTag();
	BroadcastCancelWindowOpenedIfNeeded(WindowTag, bWasWindowActive);
}

void UADCombatComponent::EndCancelWindowFromNotifyInternal(
	FGameplayTag WindowTag,
	UAnimSequenceBase* SourceAnimation,
	const int32 NotifyInstanceId)
{
	if (!WindowTag.IsValid() || NotifyInstanceId == INDEX_NONE)
	{
		return;
	}

	TMap<int32, FCancelWindowNotifyInstance>* Instances = CancelWindowNotifyInstances.Find(WindowTag);
	if (Instances == nullptr)
	{
		return;
	}

	FCancelWindowNotifyInstance* Instance = Instances->Find(NotifyInstanceId);
	if (Instance == nullptr || Instance->ActionSerial != CurrentActionSerial
		|| Instance->SourceAnimation != TObjectKey<UAnimSequenceBase>(SourceAnimation))
	{
		return;
	}

	Instance->RefCount = FMath::Max(0, Instance->RefCount - 1);
	if (Instance->RefCount <= 0)
	{
		Instances->Remove(NotifyInstanceId);
	}

	if (Instances->Num() == 0)
	{
		CancelWindowNotifyInstances.Remove(WindowTag);
		if (!ManualCancelWindowCounts.Contains(WindowTag))
		{
			ActiveCancelWindowTags.RemoveTag(WindowTag);
		}
	}

	RefreshWindowBooleans();
	SyncCancelWindowTag();
}

bool UADCombatComponent::IsCancelWindowActive(FGameplayTag WindowTag) const
{
	return WindowTag.IsValid() && ActiveCancelWindowTags.HasTagExact(WindowTag);
}

void UADCombatComponent::ResetCancelWindowState()
{
	CancelWindowNotifyInstances.Reset();
	ManualCancelWindowCounts.Reset();
	ActiveCancelWindowTags.Reset();
	RefreshWindowBooleans();
	SyncCancelWindowTag();
	PendingCancelBlendOutOverride = -1.0f;
}

void UADCombatComponent::ResetCombatState()
{
	if (CurrentActionTag.IsValid() && CurrentActionSerial != INDEX_NONE)
	{
		OnCombatActionEnded.Broadcast(CurrentActionTag, CurrentActionSerial);
	}
	if (AADCharacterBase* Character = Cast<AADCharacterBase>(GetOwner()))
	{
		if (UADHitDetectionComponent* HitDetectionComponent = Character->GetHitDetectionComponent())
		{
			HitDetectionComponent->ResetHitWindows();
			Character->GetAttackPredictionComponent()->ResetPrediction();
		}
	}
	if (auto* Character = Cast<AADCharacterBase>(GetOwner())) Character->GetCombatTimeComponent()->ClearAttackerRequests(CurrentActionSerial);
	CurrentActionTag = FGameplayTag();
	CurrentActionSerial = INDEX_NONE;
	CurrentActionAbilityClass = nullptr;
	CurrentActionTargetCharacter = nullptr;
	CurrentActionStartTime = -1.0f;
	LastCompletedActionTag = FGameplayTag();
	LastCompletedActionSerial = INDEX_NONE;
	LastCompletedActionAbilityClass = nullptr;
	ResetCancelWindowState();
}

bool UADCombatComponent::HasActiveAction() const
{
	return GetCombatSnapshot().bHasActiveAction;
}

FADCombatCancelDecision UADCombatComponent::EvaluateCancelRequest(const FADCombatCancelRequest& Request) const
{
	FADCombatCancelEvaluationSnapshot EvaluationSnapshot;
	EvaluationSnapshot.CombatSnapshot = GetCombatSnapshot();
	const UADGameplayAbility_AttackBase* AttackCDO = nullptr;
	if (CurrentActionAbilityClass != nullptr)
	{
		AttackCDO = Cast<UADGameplayAbility_AttackBase>(CurrentActionAbilityClass->GetDefaultObject());
	}

	if (AttackCDO != nullptr && AttackCDO->ActionData != nullptr)
	{
		EvaluationSnapshot.bHasCurrentActionData = true;
		const AADCharacterBase* Character = Cast<AADCharacterBase>(GetOwner());
		const UADAbilitySystemComponent* ASC = Character != nullptr ? Character->GetADAbilitySystemComponent() : nullptr;
		for (const FADCombatCancelRule& Rule : AttackCDO->ActionData->CancelRules)
		{
			FADCombatCancelRuleEvaluation& RuleEvaluation = EvaluationSnapshot.CancelRules.AddDefaulted_GetRef();
			RuleEvaluation.Rule = Rule;
			FString FailureDetail;
			RuleEvaluation.bOwnerConditionsSatisfied = Rule.OwnerConditions.Evaluate(ASC, nullptr, &FailureDetail);
			if (!RuleEvaluation.bOwnerConditionsSatisfied)
			{
				UE_LOG(LogActionDemo, Verbose,
					TEXT("[ActionDemo] Cancel rule owner conditions rejected. Action=%s Detail=%s"),
					*CurrentActionTag.ToString(), *FailureDetail);
			}
		}
	}

	return FADCombatCancelResolver::Evaluate(EvaluationSnapshot, Request);
}

void UADCombatComponent::SetPendingCancelBlendOutOverride(float BlendOutTime)
{
	PendingCancelBlendOutOverride = BlendOutTime;
}

float UADCombatComponent::ResolveCancelMontageBlendOutTime(float DefaultBlendOutTime) const
{
	return PendingCancelBlendOutOverride >= 0.0f ? PendingCancelBlendOutOverride : DefaultBlendOutTime;
}

bool UADCombatComponent::StopResidualActionMontage()
{
	if (HasActiveAction() || LastCompletedActionAbilityClass == nullptr)
	{
		return false;
	}

	const UADGameplayAbility_AttackBase* AttackCDO = Cast<UADGameplayAbility_AttackBase>(LastCompletedActionAbilityClass->GetDefaultObject());
	if (AttackCDO == nullptr || AttackCDO->ActionData == nullptr || AttackCDO->ActionData->AttackMontage == nullptr)
	{
		return false;
	}

	const AADCharacterBase* Character = Cast<AADCharacterBase>(GetOwner());
	if (Character == nullptr || Character->GetMesh() == nullptr)
	{
		return false;
	}

	UAnimInstance* AnimInstance = Character->GetMesh()->GetAnimInstance();
	if (AnimInstance == nullptr || !AnimInstance->Montage_IsActive(AttackCDO->ActionData->AttackMontage))
	{
		return false;
	}

	AnimInstance->Montage_Stop(
		AttackCDO->ActionData->CancelMontageBlendOutTime,
		AttackCDO->ActionData->AttackMontage);
	return true;
}

void UADCombatComponent::HandleHitConfirmed(const FADCombatHitEventData& HitData)
{
	FADCombatHitEventData ResolvedHitData = HitData;

	if (ResolvedHitData.InstigatorCharacter == nullptr || ResolvedHitData.TargetCharacter == nullptr)
	{
		return;
	}

	if (ResolvedHitData.InstigatorCharacter->IsDead() || ResolvedHitData.TargetCharacter->IsDead())
	{
		return;
	}


	UE_LOG(
		LogActionDemo,
		Log,
		TEXT("[ActionDemo] Combat hit confirmed. Source=%s Target=%s Action=%s Event=%s AttackTarget=%d"),
		ResolvedHitData.InstigatorCharacter != nullptr ? *ResolvedHitData.InstigatorCharacter->GetName() : TEXT("None"),
		ResolvedHitData.TargetCharacter != nullptr ? *ResolvedHitData.TargetCharacter->GetName() : TEXT("None"),
		*ResolvedHitData.SourceActionTag.ToString(),
		*ResolvedHitData.HitEventTag.ToString(),
		ResolvedHitData.bHitLockedTarget);

	if (ResolvedHitData.TargetCharacter->GetDefenseComponent()->IsSuppressed(ResolvedHitData.InstigatorCharacter, ResolvedHitData.WindowIdentity)) return;
	OnCombatHitConfirmed.Broadcast(ResolvedHitData);
	SendHitGameplayEvent(ResolvedHitData);
}

bool UADCombatComponent::CaptureHitSourceContext(const FGameplayTag& HitEventTag, FADHitSourceContext& OutContext) const
{
	OutContext = FADHitSourceContext();

	const AADCharacterBase* OwnerCharacter = Cast<AADCharacterBase>(GetOwner());
	const FADCombatSnapshot Snapshot = GetCombatSnapshot();
	if (OwnerCharacter == nullptr || OwnerCharacter->IsDead() || !Snapshot.bHasActiveAction
		|| Snapshot.CurrentActionAbilityClass == nullptr)
	{
		return false;
	}

	const UADGameplayAbility_AttackBase* AttackCDO = Cast<UADGameplayAbility_AttackBase>(
		Snapshot.CurrentActionAbilityClass->GetDefaultObject());
	if (AttackCDO == nullptr || AttackCDO->ActionData == nullptr)
	{
		return false;
	}

	OutContext.InstigatorCharacter = const_cast<AADCharacterBase*>(OwnerCharacter);
	OutContext.SourceActionTag = Snapshot.CurrentActionTag;
	OutContext.SourceActionSerial = Snapshot.CurrentActionSerial;
	OutContext.HitEventTag = HitEventTag.IsValid() ? HitEventTag : ADGameplayTags::Event_Hit_Confirm;
	OutContext.DamageEffectClass = AttackCDO->ActionData->DamageEffectClass;
	OutContext.DamageScale = FMath::Max(0.0f, AttackCDO->ActionData->DamageScale);
	OutContext.AttackTargetCharacter = CurrentActionTargetCharacter;
	// 音频 Profile 随命中窗口一起冻结；投射物或异步命中不得再读取后来切换的动作配置。
	OutContext.CombatAudioProfile = AttackCDO->ActionData->CombatAudioProfile;
	OutContext.CombatVFXProfile = AttackCDO->ActionData->CombatVFXProfile;
	return OutContext.IsValid();
}

void UADCombatComponent::FillHitDataFromCurrentAction(FADCombatHitEventData& HitData) const
{
	HitData.DamageScale = 1.0f;
	const FADCombatSnapshot Snapshot = GetCombatSnapshot();
	HitData.SourceActionTag = Snapshot.CurrentActionTag;
	HitData.SourceActionSerial = Snapshot.CurrentActionSerial;

	if (CurrentActionAbilityClass == nullptr)
	{
		return;
	}

	const UADGameplayAbility_AttackBase* AttackCDO = Cast<UADGameplayAbility_AttackBase>(CurrentActionAbilityClass->GetDefaultObject());
	if (AttackCDO == nullptr)
	{
		return;
	}

	if (AttackCDO->ActionData != nullptr)
	{
		HitData.DamageEffectClass = AttackCDO->ActionData->DamageEffectClass;
		HitData.DamageScale = FMath::Max(0.0f, AttackCDO->ActionData->DamageScale);
	}
}

void UADCombatComponent::SyncCancelWindowTag()
{
	const AActor* OwnerActor = GetOwner();
	const AADCharacterBase* Character = Cast<AADCharacterBase>(OwnerActor);
	if (Character == nullptr || Character->GetADAbilitySystemComponent() == nullptr)
	{
		return;
	}

	if (bInComboWindow)
	{
		Character->GetADAbilitySystemComponent()->AddLooseGameplayTag(ADGameplayTags::Window_Combo);
	}
	else
	{
		Character->GetADAbilitySystemComponent()->RemoveLooseGameplayTag(ADGameplayTags::Window_Combo);
	}

	if (bInActionCancelWindow)
	{
		Character->GetADAbilitySystemComponent()->AddLooseGameplayTag(ADGameplayTags::Window_Cancel_Action);
	}
	else
	{
		Character->GetADAbilitySystemComponent()->RemoveLooseGameplayTag(ADGameplayTags::Window_Cancel_Action);
	}
}

void UADCombatComponent::BroadcastCancelWindowOpenedIfNeeded(FGameplayTag WindowTag, bool bWasWindowActive)
{
	if (!bWasWindowActive && IsCancelWindowActive(WindowTag))
	{
		if (WindowTag.MatchesTagExact(ADGameplayTags::Window_Combo))
		{
			OnComboWindowOpened.Broadcast();
		}
	}
}

bool UADCombatComponent::IsAnyCancelWindowActive() const
{
	return !ActiveCancelWindowTags.IsEmpty();
}

void UADCombatComponent::RefreshWindowBooleans()
{
	bInComboWindow = IsCancelWindowActive(ADGameplayTags::Window_Combo);
	bInActionCancelWindow = IsCancelWindowActive(ADGameplayTags::Window_Cancel_Action);
}

FGameplayEventData UADCombatComponent::BuildHitGameplayEventData(const FADCombatHitEventData& HitData, const FGameplayTag& EventTag, bool bIncludeDamageEffectClass) const
{
	FGameplayEventData EventData;
	EventData.EventTag = EventTag;
	EventData.Instigator = HitData.InstigatorCharacter;
	EventData.Target = HitData.TargetCharacter;
	EventData.EventMagnitude = HitData.DamageScale;
	if (bIncludeDamageEffectClass)
	{
		EventData.OptionalObject = HitData.DamageEffectClass.Get();
	}
	UADCombatHitEventPayload* Payload = NewObject<UADCombatHitEventPayload>(const_cast<UADCombatComponent*>(this));
	Payload->HitData = HitData;
	EventData.OptionalObject2 = Payload;
	if (HitData.SourceActionTag.IsValid())
	{
		EventData.InstigatorTags.AddTag(HitData.SourceActionTag);
	}

	if (HitData.InstigatorCharacter != nullptr && HitData.InstigatorCharacter->GetADAbilitySystemComponent() != nullptr)
	{
		EventData.ContextHandle = HitData.InstigatorCharacter->GetADAbilitySystemComponent()->MakeEffectContext();
		EventData.ContextHandle.AddInstigator(HitData.InstigatorCharacter, HitData.InstigatorCharacter);
		EventData.ContextHandle.AddHitResult(HitData.HitResult, true);
	}

	return EventData;
}

void UADCombatComponent::SendHitGameplayEvent(const FADCombatHitEventData& HitData) const
{
	if (HitData.TargetCharacter == nullptr || !HitData.HitEventTag.IsValid())
	{
		return;
	}

	const FGameplayEventData EventData = BuildHitGameplayEventData(HitData, HitData.HitEventTag, /*bIncludeDamageEffectClass=*/true);
	UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(HitData.TargetCharacter, HitData.HitEventTag, EventData);
}
