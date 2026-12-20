#include "Components/Combat/ADCombatComponent.h"
#include "Components/Combat/ADCombatTimeComponent.h"
#include "Components/Combat/ADMotionWarpingCollisionScopeComponent.h"
#include "Core/ADLog.h"
#include "Components/Combat/ADDefenseComponent.h"
#include "Components/Combat/ADAttackPredictionComponent.h"

#include "AbilitySystem/ADAbilitySystemComponent.h"
#include "AbilitySystem/Abilities/ADGameplayAbility.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_AttackBase.h"
#include "AbilitySystem/Data/ADCombatActionData.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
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
	if (!ActionTag.IsValid())
	{
		return INDEX_NONE;
	}

	// 直接替换也要通知旧动作的表现层。清理期间同步启动的更新动作优先。
	const int32 PreviousSerial = NextActionSerial;
	ResetCombatState();
	if (PreviousSerial != NextActionSerial)
	{
		return INDEX_NONE;
	}
	CurrentActionTag = ActionTag;
	CurrentActionSerial = ++NextActionSerial;
	CurrentMontageInstanceID = INDEX_NONE;
	CurrentActionAbilityClass = AbilityClass;
	CurrentActionTargetCharacter = AttackTargetCharacter;
	if (auto* Character = Cast<AADCharacterBase>(GetOwner()))
	{
		CurrentActionStartTime = Character->GetCombatTimeComponent()->GetCharacterTimeSeconds();
		const auto* Attack = AbilityClass ? Cast<UADGameplayAbility_AttackBase>(AbilityClass->GetDefaultObject()) : nullptr;
		auto* PredictionData = Attack && Attack->ActionData ? Attack->ActionData->AttackPredictionData.Get() : nullptr;
		Character->GetAttackPredictionComponent()->BeginAttack(PredictionData, CurrentActionSerial);
	}

	return CurrentActionSerial;
}

AADCharacterBase* UADCombatComponent::GetCurrentActionTargetCharacter() const
{
	return CurrentActionTargetCharacter.Get();
}

void UADCombatComponent::SetCurrentActionTarget(int32 Serial, AADCharacterBase* Target)
{
	if (Serial != INDEX_NONE && Serial == CurrentActionSerial)
	{
		CurrentActionTargetCharacter = Target;
	}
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
	ClearCurrentAction();
}

void UADCombatComponent::ClearCurrentAction()
{
	const FGameplayTag EndedTag = CurrentActionTag;
	const int32 EndedSerial = CurrentActionSerial;
	CurrentActionTag = FGameplayTag();
	CurrentActionSerial = INDEX_NONE;
	CurrentMontageInstanceID = INDEX_NONE;
	CurrentActionAbilityClass = nullptr;
	CurrentActionTargetCharacter = nullptr;
	CurrentActionStartTime = -1.0;
	if (auto* Character = Cast<AADCharacterBase>(GetOwner()))
	{
		Character->GetCombatTimeComponent()->ClearAttackerRequests(EndedSerial);
		Character->GetAttackPredictionComponent()->ResetPrediction();
		Character->GetMotionWarpingCollisionScopeComponent()->ResetWarpScopes();
		Character->GetHitDetectionComponent()->ResetHitWindows();
	}

	// ASC 和结束委托均可能重入；先结束旧事实，之后只使用冻结的旧身份。
	// 投射物销毁回调也可能开启下一动作，不能移除它刚建立的窗口。
	if (CurrentActionSerial == INDEX_NONE)
	{
		ResetCancelWindowState();
	}
	if (EndedTag.IsValid() && EndedSerial != INDEX_NONE)
	{
		OnCombatActionEnded.Broadcast(EndedTag, EndedSerial);
	}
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
	Snapshot.bInComboWindow = IsCancelWindowActive(ADGameplayTags::Window_Combo);
	Snapshot.bInActionCancelWindow = IsCancelWindowActive(ADGameplayTags::Window_Cancel_Action);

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

bool UADCombatComponent::IsCurrentActionAnimation(const UAnimSequenceBase* Animation) const
{
	if (!Animation || !CurrentActionTag.IsValid() || CurrentActionSerial == INDEX_NONE || !CurrentActionAbilityClass)
	{
		return false;
	}
	const auto* Attack = Cast<UADGameplayAbility_AttackBase>(CurrentActionAbilityClass->GetDefaultObject());
	return Attack && Attack->ActionData && Attack->ActionData->AttackMontage.Get() == Animation;
}

void UADCombatComponent::RegisterActionMontageInstance(int32 ActionSerial, int32 MontageInstanceID)
{
	if (ActionSerial != INDEX_NONE && CurrentActionSerial == ActionSerial)
	{
		CurrentMontageInstanceID = MontageInstanceID;
	}
}

bool UADCombatComponent::IsCurrentActionPlayback(const UAnimSequenceBase* Animation, int32 MontageInstanceID) const
{
	return MontageInstanceID != INDEX_NONE && CurrentMontageInstanceID == MontageInstanceID
		&& IsCurrentActionAnimation(Animation);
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
	++ManualCancelWindowCounts.FindOrAdd(WindowTag);
	RefreshCancelWindow(WindowTag);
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
	RefreshCancelWindow(WindowTag);
}

void UADCombatComponent::BeginCancelWindowFromNotifyInternal(
	FGameplayTag WindowTag,
	UAnimSequenceBase* SourceAnimation,
	const int32 NotifyInstanceId)
{
	if (!WindowTag.IsValid() || NotifyInstanceId == INDEX_NONE || !IsCurrentActionAnimation(SourceAnimation))
	{
		return;
	}

	// 引擎的并发 Notify 各有唯一 ID。重复回调不能要求另一条 End 才能关闭。
	auto& Instances = CancelWindowNotifyInstances.FindOrAdd(WindowTag);
	if (!Instances.Contains(NotifyInstanceId))
	{
		Instances.Add(NotifyInstanceId, { CurrentActionSerial, TObjectKey<UAnimSequenceBase>(SourceAnimation) });
		RefreshCancelWindow(WindowTag);
	}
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

	Instances->Remove(NotifyInstanceId);
	if (Instances->IsEmpty())
	{
		CancelWindowNotifyInstances.Remove(WindowTag);
	}
	RefreshCancelWindow(WindowTag);
}

bool UADCombatComponent::IsCancelWindowActive(FGameplayTag WindowTag) const
{
	return WindowTag.IsValid() && ActiveCancelWindowTags.HasTagExact(WindowTag);
}

void UADCombatComponent::ResetCancelWindowState()
{
	CancelWindowNotifyInstances.Reset();
	ManualCancelWindowCounts.Reset();
	PendingCancelBlendOutOverride = -1.0f;
	// ASC 的标签变化可以重入，不能一边遍历一边修改同一个容器。
	const FGameplayTagContainer PreviousTags = ActiveCancelWindowTags;
	for (const FGameplayTag& Tag : PreviousTags)
	{
		RefreshCancelWindow(Tag);
	}
}

void UADCombatComponent::ResetCombatState()
{
	LastCompletedActionTag = FGameplayTag();
	LastCompletedActionSerial = INDEX_NONE;
	LastCompletedActionAbilityClass = nullptr;
	ClearCurrentAction();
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

void UADCombatComponent::RefreshCancelWindow(FGameplayTag WindowTag)
{
	const bool bActive = ManualCancelWindowCounts.Contains(WindowTag) || CancelWindowNotifyInstances.Contains(WindowTag);
	if (bActive == IsCancelWindowActive(WindowTag))
	{
		return;
	}

	if (bActive)
	{
		ActiveCancelWindowTags.AddTag(WindowTag);
	}
	else
	{
		ActiveCancelWindowTags.RemoveTag(WindowTag);
	}

	const bool bCombo = WindowTag.MatchesTagExact(ADGameplayTags::Window_Combo);
	if (!bCombo && !WindowTag.MatchesTagExact(ADGameplayTags::Window_Cancel_Action))
	{
		return;
	}

	const int32 OpeningSerial = CurrentActionSerial;
	const auto* Character = Cast<AADCharacterBase>(GetOwner());
	if (auto* ASC = Character ? Character->GetADAbilitySystemComponent() : nullptr)
	{
		// 只增减本组件的一份引用，保留其他 GE 或调用方的同名标签。
		if (bActive)
		{
			ASC->AddLooseGameplayTag(WindowTag);
		}
		else
		{
			ASC->RemoveLooseGameplayTag(WindowTag);
		}
	}
	if (bCombo && bActive && OpeningSerial == CurrentActionSerial && IsCancelWindowActive(WindowTag))
	{
		OnComboWindowOpened.Broadcast();
	}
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
