#include "Components/Combat/ADCombatComponent.h"
#include "Core/ADLog.h"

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
		}
	}
	CurrentActionTag = ActionTag;
	CurrentActionSerial = ++NextActionSerial;
	CurrentActionAbilityClass = AbilityClass;
	CurrentActionTargetCharacter = AttackTargetCharacter;
	CurrentActionStartTime = GetWorld() != nullptr ? GetWorld()->GetTimeSeconds() : -1.0f;
	LastCompletedActionTag = FGameplayTag();
	LastCompletedActionSerial = INDEX_NONE;
	LastCompletedActionAbilityClass = nullptr;
	ResetCancelWindowState();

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

	const float CurrentTime = GetWorld() != nullptr ? GetWorld()->GetTimeSeconds() : -1.0f;
	Snapshot.ActionElapsedTime = CurrentActionStartTime >= 0.0f && CurrentTime >= 0.0f
		? FMath::Max(0.0f, CurrentTime - CurrentActionStartTime)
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
	if (SourceInputTag.IsValid())
	{
		AbilityQueue = Character->GetAbilityQueueComponent();
		if (AbilityQueue == nullptr || !AbilityQueue->HasBufferedInput() ||
			!AbilityQueue->GetBufferedInputTag().MatchesTagExact(SourceInputTag))
		{
			return FADCombatAbilityExecutionResult::Failure(
				EADCombatAbilityFailureReason::BufferedInputUnavailable,
				FString::Printf(TEXT("RequestedInput=%s Queue=%s HasBufferedInput=%s BufferedInput=%s"),
					*SourceInputTag.ToString(), AbilityQueue != nullptr ? TEXT("valid") : TEXT("null"),
					AbilityQueue != nullptr && AbilityQueue->HasBufferedInput() ? TEXT("true") : TEXT("false"),
					AbilityQueue != nullptr ? *AbilityQueue->GetBufferedInputTag().ToString() : TEXT("None")));
		}
		bResolvedHighPriority = AbilityQueue->IsBufferedInputHighPriority();
	}

	FADCombatAbilityExecutionResult ActivationResult = Character->GetADAbilitySystemComponent()->TryActivateGrantedAbilityByActionTagDetailed(
		ActionTag, ResolvedInputTag, bResolvedHighPriority);
	if (!ActivationResult.bSucceeded)
	{
		return ActivationResult;
	}

	if (AbilityQueue != nullptr)
	{
		FGameplayTag ConsumedInputTag;
		bool bConsumedHighPriority = false;
		if (!AbilityQueue->ConsumeBufferedInputIfMatches(SourceInputTag, ConsumedInputTag, bConsumedHighPriority))
		{
			return FADCombatAbilityExecutionResult::Failure(
				EADCombatAbilityFailureReason::BufferedInputConsumeFailed,
				FString::Printf(TEXT("Ability activated but buffered input changed before consumption. RequestedInput=%s"), *SourceInputTag.ToString()));
		}
	}

	return FADCombatAbilityExecutionResult::Success();
}

void UADCombatComponent::BeginComboWindowFromNotify(UAnimSequenceBase* SourceAnimation)
{
	BeginCancelWindowInternal(ADGameplayTags::Window_Combo, SourceAnimation);
}

void UADCombatComponent::EndComboWindowFromNotify(UAnimSequenceBase* SourceAnimation)
{
	EndCancelWindowInternal(ADGameplayTags::Window_Combo, SourceAnimation);
}

void UADCombatComponent::BeginActionCancelWindowFromNotify(UAnimSequenceBase* SourceAnimation)
{
	BeginCancelWindowInternal(ADGameplayTags::Window_Cancel_Action, SourceAnimation);
}

void UADCombatComponent::EndActionCancelWindowFromNotify(UAnimSequenceBase* SourceAnimation)
{
	EndCancelWindowInternal(ADGameplayTags::Window_Cancel_Action, SourceAnimation);
}

void UADCombatComponent::BeginCancelWindowByTag(FGameplayTag WindowTag)
{
	BeginCancelWindowInternal(WindowTag, nullptr);
}

void UADCombatComponent::EndCancelWindowByTag(FGameplayTag WindowTag)
{
	EndCancelWindowInternal(WindowTag, nullptr);
}

void UADCombatComponent::BeginCancelWindowInternal(FGameplayTag WindowTag, UAnimSequenceBase* SourceAnimation)
{
	if (!WindowTag.IsValid())
	{
		return;
	}

	const bool bWasWindowActive = IsCancelWindowActive(WindowTag);
	TMap<TObjectKey<UAnimSequenceBase>, int32>& CountsByAnim = CancelWindowNotifyCounts.FindOrAdd(WindowTag);
	++CountsByAnim.FindOrAdd(TObjectKey<UAnimSequenceBase>(SourceAnimation));
	ActiveCancelWindowTags.AddTag(WindowTag);
	RefreshWindowBooleans();
	SyncCancelWindowTag();
	BroadcastCancelWindowOpenedIfNeeded(WindowTag, bWasWindowActive);
}

void UADCombatComponent::EndCancelWindowInternal(FGameplayTag WindowTag, UAnimSequenceBase* SourceAnimation)
{
	if (!WindowTag.IsValid())
	{
		return;
	}

	TMap<TObjectKey<UAnimSequenceBase>, int32>* CountsByAnim = CancelWindowNotifyCounts.Find(WindowTag);
	if (CountsByAnim == nullptr)
	{
		return;
	}

	// 迟到的 NotifyEnd 若来自未在本窗口登记过的动画（例如被打断的旧 Montage），直接忽略，
	// 不允许它递减当前动作动画的窗口计数。
	const TObjectKey<UAnimSequenceBase> AnimKey(SourceAnimation);
	int32* WindowCount = CountsByAnim->Find(AnimKey);
	if (WindowCount == nullptr)
	{
		return;
	}

	*WindowCount = FMath::Max(0, *WindowCount - 1);
	if (*WindowCount <= 0)
	{
		CountsByAnim->Remove(AnimKey);
	}

	if (CountsByAnim->Num() == 0)
	{
		CancelWindowNotifyCounts.Remove(WindowTag);
		ActiveCancelWindowTags.RemoveTag(WindowTag);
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
	CancelWindowNotifyCounts.Reset();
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
		}
	}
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
		EvaluationSnapshot.CancelRules = AttackCDO->ActionData->CancelRules;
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

	if (TryHandlePerfectDodge(ResolvedHitData))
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
		OnTaggedCancelWindowOpened.Broadcast(WindowTag);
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

bool UADCombatComponent::TryHandlePerfectDodge(const FADCombatHitEventData& HitData) const
{
	if (HitData.TargetCharacter == nullptr || HitData.TargetCharacter->GetADAbilitySystemComponent() == nullptr)
	{
		return false;
	}

	if (!HitData.TargetCharacter->GetADAbilitySystemComponent()->HasMatchingGameplayTag(ADGameplayTags::State_Dodge_Perfect))
	{
		return false;
	}

	UE_LOG(
		LogActionDemo,
		Log,
		TEXT("[ActionDemo] Perfect dodge triggered. Source=%s Target=%s Action=%s"),
		HitData.InstigatorCharacter != nullptr ? *HitData.InstigatorCharacter->GetName() : TEXT("None"),
		*HitData.TargetCharacter->GetName(),
		*HitData.SourceActionTag.ToString());

	SendPerfectDodgeGameplayEvent(HitData);
	return true;
}

void UADCombatComponent::SendPerfectDodgeGameplayEvent(const FADCombatHitEventData& HitData) const
{
	if (HitData.TargetCharacter == nullptr)
	{
		return;
	}

	const FGameplayEventData EventData = BuildHitGameplayEventData(HitData, ADGameplayTags::Event_Defense_PerfectDodge, /*bIncludeDamageEffectClass=*/false);
	UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(
		HitData.TargetCharacter,
		ADGameplayTags::Event_Defense_PerfectDodge,
		EventData);
}
