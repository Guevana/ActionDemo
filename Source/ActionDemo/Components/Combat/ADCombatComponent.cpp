#include "Components/Combat/ADCombatComponent.h"
#include "Core/ADLog.h"

#include "AbilitySystem/ADAbilitySystemComponent.h"
#include "AbilitySystem/Abilities/ADGameplayAbility.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_AttackBase.h"
#include "AbilitySystem/Data/ADCombatActionData.h"
#include "Animation/AnimInstance.h"
#include "Character/Base/ADCharacterBase.h"
#include "Components/Combat/ADCombatHitReceiverInterface.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/Tags/ADGameplayTags.h"
#include "GameFramework/Actor.h"
#include "AbilitySystemBlueprintLibrary.h"

UADCombatComponent::UADCombatComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

int32 UADCombatComponent::NotifyActionStartedWithContext(const FGameplayTag& ActionTag, TSubclassOf<UGameplayAbility> AbilityClass)
{
	CurrentActionTag = ActionTag;
	CurrentActionSerial = ++NextActionSerial;
	CurrentActionAbilityClass = AbilityClass;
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
	CurrentActionTag = FGameplayTag();
	CurrentActionSerial = INDEX_NONE;
	CurrentActionAbilityClass = nullptr;
	CurrentActionStartTime = -1.0f;
	ResetCancelWindowState();
}

bool UADCombatComponent::IsCurrentActionContext(const FGameplayTag& ActionTag, int32 ActionSerial) const
{
	if (!CurrentActionTag.MatchesTagExact(ActionTag))
	{
		return false;
	}

	return ActionSerial == INDEX_NONE || CurrentActionSerial == ActionSerial;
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
	CurrentActionTag = FGameplayTag();
	CurrentActionSerial = INDEX_NONE;
	CurrentActionAbilityClass = nullptr;
	CurrentActionStartTime = -1.0f;
	LastCompletedActionTag = FGameplayTag();
	LastCompletedActionSerial = INDEX_NONE;
	LastCompletedActionAbilityClass = nullptr;
	ResetCancelWindowState();
}

bool UADCombatComponent::HasActiveAction() const
{
	return CurrentActionTag.IsValid();
}

FADCombatCancelDecision UADCombatComponent::EvaluateCancelRequest(const FADCombatCancelRequest& Request) const
{
	FADCombatCancelDecision Decision;

	// 无动作占用时直接放行；此处 FailureReason 仅作诊断标注（bCanActivateTarget 已为 true），
	// 调用方只应在 bCanActivateTarget 为 false 时把 FailureReason 当失败原因使用。
	if (!HasActiveAction())
	{
		Decision.bCanActivateTarget = true;
		Decision.FailureReason = EADCancelFailureReason::NoActiveAction;
		return Decision;
	}

	if (Request.bForceCancel)
	{
		Decision.bCanActivateTarget = true;
		Decision.bShouldCancelCurrentAction = true;
		return Decision;
	}

	const UADGameplayAbility_AttackBase* AttackCDO = nullptr;
	if (CurrentActionAbilityClass != nullptr)
	{
		AttackCDO = Cast<UADGameplayAbility_AttackBase>(CurrentActionAbilityClass->GetDefaultObject());
	}

	if (AttackCDO == nullptr || AttackCDO->ActionData == nullptr)
	{
		Decision.FailureReason = EADCancelFailureReason::NoCurrentActionData;
		return Decision;
	}

	const float CurrentTime = GetWorld() != nullptr ? GetWorld()->GetTimeSeconds() : -1.0f;
	const float ElapsedTime = CurrentActionStartTime >= 0.0f && CurrentTime >= 0.0f ? CurrentTime - CurrentActionStartTime : 0.0f;
	bool bFoundMatchingRule = false;
	bool bFoundRuleInTimeRange = false;

	// 规则判定分三层：① 输入/目标 Ability 匹配 → ② 动作时间范围 → ③ 窗口满足或高优先级绕过；
	// 任一层不满足则继续尝试下一条规则，最终失败原因取"走得最深"的那一层。
	for (const FADCombatCancelRule& Rule : AttackCDO->ActionData->CancelRules)
	{
		if (!DoesCancelRuleMatchRequest(Rule, Request))
		{
			continue;
		}

		bFoundMatchingRule = true;
		if (ElapsedTime < Rule.MinActionElapsedTime || (Rule.MaxActionElapsedTime >= 0.0f && ElapsedTime > Rule.MaxActionElapsedTime))
		{
			continue;
		}

		bFoundRuleInTimeRange = true;
		const bool bWindowSatisfied = !Rule.bRequiresWindow ||
			(Rule.RequiredWindowTag.IsValid() ? IsCancelWindowActive(Rule.RequiredWindowTag) : IsAnyCancelWindowActive());
		const bool bBypassWindow = Request.bHighPriority && Rule.bAllowHighPriorityBypassWindow;
		if (!bWindowSatisfied && !bBypassWindow)
		{
			continue;
		}

		Decision.bCanActivateTarget = true;
		Decision.bShouldCancelCurrentAction = true;
		Decision.FailureReason = EADCancelFailureReason::None;
		Decision.MatchedRule = Rule;
		return Decision;
	}

	Decision.FailureReason = bFoundMatchingRule
		? (bFoundRuleInTimeRange ? EADCancelFailureReason::WindowNotOpen : EADCancelFailureReason::OutsideActionTimeRange)
		: EADCancelFailureReason::NoMatchingRule;
	return Decision;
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
	FillHitDataFromCurrentAction(ResolvedHitData);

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
		TEXT("[ActionDemo] Combat hit confirmed. Source=%s Target=%s Action=%s Event=%s LockedTarget=%d"),
		ResolvedHitData.InstigatorCharacter != nullptr ? *ResolvedHitData.InstigatorCharacter->GetName() : TEXT("None"),
		ResolvedHitData.TargetCharacter != nullptr ? *ResolvedHitData.TargetCharacter->GetName() : TEXT("None"),
		*ResolvedHitData.SourceActionTag.ToString(),
		*ResolvedHitData.HitEventTag.ToString(),
		ResolvedHitData.bHitLockedTarget);

	OnCombatHitConfirmed.Broadcast(ResolvedHitData);
	SendHitGameplayEvent(ResolvedHitData);
}

void UADCombatComponent::FillHitDataFromCurrentAction(FADCombatHitEventData& HitData) const
{
	HitData.DamageScale = 1.0f;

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

bool UADCombatComponent::DoesCancelRuleMatchRequest(const FADCombatCancelRule& Rule, const FADCombatCancelRequest& Request) const
{
	bool bHasAnyMatchField = false;

	if (Rule.InputTag.IsValid())
	{
		bHasAnyMatchField = true;
		if (!Request.InputTag.MatchesTagExact(Rule.InputTag))
		{
			return false;
		}
	}

	if (Rule.TargetAbilityTag.IsValid())
	{
		bHasAnyMatchField = true;
		if (!Request.TargetAbilityTag.MatchesTagExact(Rule.TargetAbilityTag))
		{
			return false;
		}
	}

	if (Rule.TargetAbilityClass != nullptr)
	{
		bHasAnyMatchField = true;
		if (Request.TargetAbilityClass == nullptr || !Request.TargetAbilityClass->IsChildOf(Rule.TargetAbilityClass))
		{
			return false;
		}
	}

	return bHasAnyMatchField;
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

	if (HitData.TargetCharacter->GetClass()->ImplementsInterface(UADCombatHitReceiverInterface::StaticClass()))
	{
		IADCombatHitReceiverInterface::Execute_ReceiveCombatHit(HitData.TargetCharacter, HitData);
	}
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
