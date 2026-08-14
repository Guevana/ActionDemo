#include "AbilitySystem/Abilities/ADGameplayAbility_AttackBase.h"
#include "Core/ADLog.h"

#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "Animation/AnimInstance.h"
#include "AbilitySystem/Data/ADCombatActionData.h"
#include "Character/Base/ADCharacterBase.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Components/Combat/ADAerialCombatComponent.h"
#include "Components/Target/ADTargetingComponent.h"
#include "Core/Tags/ADGameplayTags.h"
#include "GameFramework/Character.h"
#include "MotionWarpingComponent.h"

UADGameplayAbility_AttackBase::UADGameplayAbility_AttackBase()
{
	InputTag = ADGameplayTags::Input_Attack_Light;
	bRequiresActionCancelRule = true;
	ActivationBlockedTags.AddTag(ADGameplayTags::State_Dead);
	ActivationBlockedTags.AddTag(ADGameplayTags::State_Hit_React);
}

bool UADGameplayAbility_AttackBase::CanActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags,
	const FGameplayTagContainer* TargetTags,
	FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}

	if (ActionData == nullptr || !ActionData->AerialSettings.IsAerialAction())
	{
		return true;
	}

	const AADCharacterBase* Character = ActorInfo != nullptr ? Cast<AADCharacterBase>(ActorInfo->AvatarActor.Get()) : nullptr;
	return Character != nullptr
		&& Character->GetAerialCombatComponent() != nullptr
		&& Character->GetAerialCombatComponent()->CanBeginAerialAction(ActionData->AerialSettings);
}

void UADGameplayAbility_AttackBase::ActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	bAttackFinishTaskStarted = false;
	bAttackFinishedReceived = false;
	AttackMontageTask = nullptr;
	AttackFinishedEventTask = nullptr;
	AerialDescentEventTask = nullptr;
	RegisteredAerialCycleSerial = INDEX_NONE;
	bHandlingAerialLanding = false;
	bLandingSectionStarted = false;

	if (ActionData == nullptr)
	{
		UE_LOG(LogActionDemo, Warning, TEXT("[ActionDemo] Attack ability %s has no ActionData."), *GetNameSafe(GetClass()));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	NotifyAttackStarted();
	if (ActionData->AerialSettings.IsAerialAction())
	{
		AADCharacterBase* Character = Cast<AADCharacterBase>(GetAvatarActorFromActorInfo());
		UADAerialCombatComponent* AerialComponent = Character != nullptr ? Character->GetAerialCombatComponent() : nullptr;
		if (AerialComponent == nullptr || !AerialComponent->BeginAerialAction(ActionData->AerialSettings, RegisteredActionSerial))
		{
			UE_LOG(LogActionDemo, Warning, TEXT("[ActionDemo] Aerial action activation lost its preflight. Ability=%s ActionSerial=%d"),
				*GetNameSafe(GetClass()), RegisteredActionSerial);
			EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
			return;
		}

		RegisteredAerialCycleSerial = AerialComponent->GetSnapshot().AirborneCycleSerial;
		AerialComponent->OnAerialLanded.AddUObject(this, &UADGameplayAbility_AttackBase::HandleAerialLanded);
	}

	TryUpdateLockOnWarpTarget();

	StartAttackFinishedEventTask();
	StartAerialDescentEventTask();
	const bool bMontageTaskStarted = ActionData->bAutoPlayMontage && PlayAttackMontage();
	if (ActionData->AerialSettings.UsesImmediateLoopDescent())
	{
		if (!bMontageTaskStarted || !BeginImmediateAerialDescent())
		{
			if (!bIsAbilityEnding)
			{
				UE_LOG(LogActionDemo, Error,
					TEXT("[ActionDemo] Landing attack failed to start its montage/descent. Ability=%s Montage=%s CycleSerial=%d ActionSerial=%d"),
					*GetNameSafe(GetClass()), *GetNameSafe(ActionData->AttackMontage),
					RegisteredAerialCycleSerial, RegisteredActionSerial);
				EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
			}
			return;
		}
	}

	if (ActionData->bAutoEndAbility && !bMontageTaskStarted)
	{
		StartAttackTimelineTasks(ActionData->DefaultAttackDuration);
	}

	K2_OnAbilityActivated();
	K2_OnAttackStarted();
}

void UADGameplayAbility_AttackBase::EndAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility,
	bool bWasCancelled)
{
	if (bWasCancelled)
	{
		StopAttackMontage();
	}

	if (AADCharacterBase* Character = Cast<AADCharacterBase>(GetAvatarActorFromActorInfo()))
	{
		if (UADAerialCombatComponent* AerialComponent = Character->GetAerialCombatComponent())
		{
			AerialComponent->OnAerialLanded.RemoveAll(this);
			if (ActionData != nullptr && ActionData->AerialSettings.IsAerialAction())
			{
				AerialComponent->EndAerialAction(RegisteredActionSerial);
			}
		}
	}

	NotifyAttackEnded();
	K2_OnAbilityEnded(bWasCancelled);
	bAttackFinishTaskStarted = false;
	bAttackFinishedReceived = false;
	AttackMontageTask = nullptr;
	AttackFinishedEventTask = nullptr;
	AerialDescentEventTask = nullptr;
	RegisteredAerialCycleSerial = INDEX_NONE;
	bHandlingAerialLanding = false;
	bLandingSectionStarted = false;

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

bool UADGameplayAbility_AttackBase::TryUpdateLockOnWarpTarget()
{
	if (ActionData == nullptr || !ActionData->bUpdateLockOnWarpTargetOnCommit || ActionData->LockOnWarpTargetName.IsNone())
	{
		return false;
	}

	AADCharacterBase* Character = Cast<AADCharacterBase>(GetAvatarActorFromActorInfo());
	if (Character == nullptr || Character->IsDead() || Character->GetMotionWarpingComponent() == nullptr)
	{
		return false;
	}

	if (!ActionData->bUseLockedTargetForWarping || Character->GetTargetingComponent() == nullptr)
	{
		ClearLockOnWarpTarget();
		return false;
	}

	AActor* CurrentTarget = Character->GetTargetingComponent()->CurrentTarget;
	if (!IsValidLockOnWarpTarget(CurrentTarget))
	{
		ClearLockOnWarpTarget();
		return false;
	}

	FVector ToTarget = CurrentTarget->GetActorLocation() - Character->GetActorLocation();
	ToTarget.Z = 0.0f;
	if (ToTarget.IsNearlyZero())
	{
		ClearLockOnWarpTarget();
		return false;
	}

	const FVector ForwardToTarget = ToTarget.GetSafeNormal();
	const FVector RightToTarget = FVector::CrossProduct(FVector::UpVector, ForwardToTarget).GetSafeNormal();
	const FVector TargetLocation = CurrentTarget->GetActorLocation()
		+ ForwardToTarget * ActionData->LockOnWarpTargetForwardOffset
		+ RightToTarget * ActionData->LockOnWarpTargetRightOffset
		+ FVector::UpVector * ActionData->LockOnWarpTargetUpOffset;
	const FRotator TargetRotation(0.0f, ForwardToTarget.Rotation().Yaw, 0.0f);

	Character->GetMotionWarpingComponent()->AddOrUpdateWarpTargetFromTransform(
		ActionData->LockOnWarpTargetName,
		FTransform(TargetRotation, TargetLocation));
	return true;
}

void UADGameplayAbility_AttackBase::ClearLockOnWarpTarget() const
{
	const AADCharacterBase* Character = Cast<AADCharacterBase>(GetAvatarActorFromActorInfo());
	if (Character != nullptr && Character->GetMotionWarpingComponent() != nullptr && ActionData != nullptr && !ActionData->LockOnWarpTargetName.IsNone())
	{
		Character->GetMotionWarpingComponent()->RemoveWarpTarget(ActionData->LockOnWarpTargetName);
	}
}

bool UADGameplayAbility_AttackBase::IsValidLockOnWarpTarget(const AActor* TargetActor) const
{
	const AADCharacterBase* Character = Cast<AADCharacterBase>(GetAvatarActorFromActorInfo());
	return Character != nullptr && AADCharacterBase::IsAliveCombatTarget(TargetActor, Character);
}

void UADGameplayAbility_AttackBase::NotifyAttackStarted()
{
	AADCharacterBase* Character = Cast<AADCharacterBase>(GetAvatarActorFromActorInfo());
	if (Character == nullptr || Character->GetCombatComponent() == nullptr)
	{
		return;
	}

	RegisteredActionSerial = Character->GetCombatComponent()->NotifyActionStartedWithContext(AbilityTag, GetClass());
	bCombatStateRegistered = true;
}

void UADGameplayAbility_AttackBase::NotifyAttackEnded()
{
	if (!bCombatStateRegistered)
	{
		return;
	}

	if (AADCharacterBase* Character = Cast<AADCharacterBase>(GetAvatarActorFromActorInfo()))
	{
		if (Character->GetCombatComponent() != nullptr)
		{
			Character->GetCombatComponent()->NotifyActionEndedByContext(AbilityTag, RegisteredActionSerial);
		}
	}

	bCombatStateRegistered = false;
	RegisteredActionSerial = INDEX_NONE;
}

bool UADGameplayAbility_AttackBase::PlayAttackMontage()
{
	if (ActionData == nullptr || ActionData->AttackMontage == nullptr)
	{
		return false;
	}

	AttackMontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
		this,
		TEXT("AttackMontage"),
		ActionData->AttackMontage,
		1.0f,
		ActionData->AerialSettings.ResolveMontageStartSection(),
		false);

	if (AttackMontageTask == nullptr)
	{
		return false;
	}

	AttackMontageTask->OnCompleted.AddDynamic(this, &UADGameplayAbility_AttackBase::HandleAttackMontageCompleted);
	AttackMontageTask->OnInterrupted.AddDynamic(this, &UADGameplayAbility_AttackBase::HandleAttackMontageAborted);
	AttackMontageTask->OnCancelled.AddDynamic(this, &UADGameplayAbility_AttackBase::HandleAttackMontageAborted);
	AttackMontageTask->ReadyForActivation();
	return true;
}

void UADGameplayAbility_AttackBase::StartAttackFinishedEventTask()
{
	AttackFinishedEventTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(
		this,
		ADGameplayTags::Event_Attack_Finished,
		nullptr,
		false,
		true);

	if (AttackFinishedEventTask != nullptr)
	{
		AttackFinishedEventTask->EventReceived.AddDynamic(this, &UADGameplayAbility_AttackBase::HandleAttackFinishedEvent);
		AttackFinishedEventTask->ReadyForActivation();
	}
}

void UADGameplayAbility_AttackBase::StartAerialDescentEventTask()
{
	if (ActionData == nullptr || !ActionData->AerialSettings.RequiresDescentNotify())
	{
		return;
	}

	AerialDescentEventTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(
		this, ADGameplayTags::Event_Aerial_Descent, nullptr, false, true);
	if (AerialDescentEventTask != nullptr)
	{
		AerialDescentEventTask->EventReceived.AddDynamic(this, &UADGameplayAbility_AttackBase::HandleAerialDescentEvent);
		AerialDescentEventTask->ReadyForActivation();
	}
}

bool UADGameplayAbility_AttackBase::BeginImmediateAerialDescent()
{
	if (bIsAbilityEnding || !IsRegisteredActionCurrent() || ActionData == nullptr
		|| ActionData->AttackMontage == nullptr || !ActionData->AerialSettings.UsesImmediateLoopDescent())
	{
		return false;
	}

	// 资产校验负责编辑期反馈；运行时仍做同一拓扑防线，避免缺 Section 时误入永久循环。
	const FADAerialActionSettings& AerialSettings = ActionData->AerialSettings;
	const int32 StartSectionIndex = ActionData->AttackMontage->GetSectionIndex(AerialSettings.StartSectionName);
	const int32 LoopSectionIndex = ActionData->AttackMontage->GetSectionIndex(AerialSettings.LoopSectionName);
	const int32 LandingSectionIndex = ActionData->AttackMontage->GetSectionIndex(AerialSettings.LandingSectionName);
	if (StartSectionIndex == INDEX_NONE || LoopSectionIndex == INDEX_NONE || LandingSectionIndex == INDEX_NONE
		|| StartSectionIndex == LoopSectionIndex || StartSectionIndex == LandingSectionIndex || LoopSectionIndex == LandingSectionIndex
		|| ActionData->AttackMontage->CompositeSections[StartSectionIndex].NextSectionName != AerialSettings.LoopSectionName
		|| ActionData->AttackMontage->CompositeSections[LoopSectionIndex].NextSectionName != AerialSettings.LoopSectionName)
	{
		return false;
	}

	AADCharacterBase* Character = Cast<AADCharacterBase>(GetAvatarActorFromActorInfo());
	UADAerialCombatComponent* AerialComponent = Character != nullptr ? Character->GetAerialCombatComponent() : nullptr;
	return AerialComponent != nullptr
		&& AerialComponent->BeginDescent(RegisteredAerialCycleSerial, RegisteredActionSerial);
}

bool UADGameplayAbility_AttackBase::TryEnterLandingSection()
{
	if (bLandingSectionStarted || ActionData == nullptr || ActionData->AttackMontage == nullptr
		|| !ActionData->AerialSettings.UsesImmediateLoopDescent())
	{
		return false;
	}

	const FName LandingSectionName = ActionData->AerialSettings.LandingSectionName;
	if (LandingSectionName.IsNone() || ActionData->AttackMontage->GetSectionIndex(LandingSectionName) == INDEX_NONE)
	{
		return false;
	}

	const ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	UAnimInstance* AnimInstance = Character != nullptr && Character->GetMesh() != nullptr
		? Character->GetMesh()->GetAnimInstance()
		: nullptr;
	if (AnimInstance == nullptr || !AnimInstance->Montage_IsActive(ActionData->AttackMontage))
	{
		return false;
	}

	bLandingSectionStarted = true;
	AnimInstance->Montage_JumpToSection(LandingSectionName, ActionData->AttackMontage);
	return true;
}

void UADGameplayAbility_AttackBase::StopAttackMontage(float OverrideBlendOutTime) const
{
	const ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	if (Character == nullptr || ActionData == nullptr || ActionData->AttackMontage == nullptr || Character->GetMesh() == nullptr)
	{
		return;
	}

	if (UAnimInstance* AnimInstance = Character->GetMesh()->GetAnimInstance())
	{
		float BlendOutTime = OverrideBlendOutTime >= 0.0f ? OverrideBlendOutTime : ActionData->CancelMontageBlendOutTime;
		if (OverrideBlendOutTime < 0.0f)
		{
			if (const AADCharacterBase* ADCharacter = Cast<AADCharacterBase>(Character))
			{
				if (ADCharacter->GetCombatComponent() != nullptr)
				{
					BlendOutTime = ADCharacter->GetCombatComponent()->ResolveCancelMontageBlendOutTime(BlendOutTime);
				}
			}
		}

		AnimInstance->Montage_Stop(BlendOutTime, ActionData->AttackMontage);
	}
}

void UADGameplayAbility_AttackBase::HandleAerialDescentEvent(FGameplayEventData Payload)
{
	if (bIsAbilityEnding || !IsRegisteredActionCurrent()
		|| ActionData == nullptr || !ActionData->AerialSettings.IsAerialAction()
		|| Payload.OptionalObject.Get() != ActionData->AttackMontage)
	{
		return;
	}

	AADCharacterBase* Character = Cast<AADCharacterBase>(GetAvatarActorFromActorInfo());
	if (Character != nullptr && Character->GetAerialCombatComponent() != nullptr)
	{
		Character->GetAerialCombatComponent()->BeginDescent(RegisteredAerialCycleSerial, RegisteredActionSerial);
	}
}

void UADGameplayAbility_AttackBase::HandleAerialLanded(int32 AirborneCycleSerial, int32 ActionSerial)
{
	if (bIsAbilityEnding || !IsRegisteredActionCurrent()
		|| AirborneCycleSerial != RegisteredAerialCycleSerial || ActionSerial != RegisteredActionSerial)
	{
		return;
	}

	if (ActionData != nullptr && ActionData->AerialSettings.UsesImmediateLoopDescent())
	{
		if (TryEnterLandingSection())
		{
			return;
		}

		UE_LOG(LogActionDemo, Error,
			TEXT("[ActionDemo] Landing attack could not enter its landing section. Ability=%s Montage=%s Section=%s CycleSerial=%d ActionSerial=%d"),
			*GetNameSafe(GetClass()), *GetNameSafe(ActionData->AttackMontage),
			*ActionData->AerialSettings.LandingSectionName.ToString(), AirborneCycleSerial, ActionSerial);
		EndAbility(this->CurrentSpecHandle, GetCurrentActorInfo(), GetCurrentActivationInfo(), true, true);
		return;
	}

	float BlendOutTime = 0.05f;
	if (const AADCharacterBase* Character = Cast<AADCharacterBase>(GetAvatarActorFromActorInfo()))
	{
		if (Character->GetAerialCombatComponent() != nullptr)
		{
			BlendOutTime = Character->GetAerialCombatComponent()->GetLandingMontageBlendOutTime();
		}
	}
	bHandlingAerialLanding = true;
	StopAttackMontage(BlendOutTime);
	bAttackFinishedReceived = true;
	K2_OnAttackFinished();
	EndAbility(this->CurrentSpecHandle, GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
}

bool UADGameplayAbility_AttackBase::IsRegisteredActionCurrent() const
{
	const AADCharacterBase* Character = Cast<AADCharacterBase>(GetAvatarActorFromActorInfo());
	return Character != nullptr && Character->GetCombatComponent() != nullptr
		&& RegisteredActionSerial != INDEX_NONE
		&& Character->GetCombatComponent()->IsCurrentActionContext(AbilityTag, RegisteredActionSerial);
}

void UADGameplayAbility_AttackBase::StartAttackTimelineTasks(float AttackDuration)
{
	if (!bIsAbilityEnding && !bAttackFinishTaskStarted && AttackDuration > 0.0f)
	{
		UAbilityTask_WaitDelay* FinishTask = UAbilityTask_WaitDelay::WaitDelay(this, AttackDuration);
		if (FinishTask == nullptr)
		{
			return;
		}

		bAttackFinishTaskStarted = true;
		FinishTask->OnFinish.AddDynamic(this, &UADGameplayAbility_AttackBase::HandleAttackFinished);
		FinishTask->ReadyForActivation();
	}
}

void UADGameplayAbility_AttackBase::HandleAttackFinished()
{
	// 与其余迟到回调处理器保持一致：结束中的 Ability 不允许被兜底任务再次结束。
	if (bIsAbilityEnding || !IsRegisteredActionCurrent())
	{
		return;
	}

	bAttackFinishedReceived = true;
	K2_OnAttackFinished();
	EndAbility(this->CurrentSpecHandle, GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
}

void UADGameplayAbility_AttackBase::HandleAttackFinishedEvent(FGameplayEventData Payload)
{
	if (bIsAbilityEnding || !IsRegisteredActionCurrent() || ActionData == nullptr || ActionData->AttackMontage == nullptr)
	{
		return;
	}

	const UObject* EventSourceObject = Payload.OptionalObject.Get();
	if (EventSourceObject != ActionData->AttackMontage)
	{
		UE_LOG(
			LogActionDemo,
			Verbose,
			TEXT("[ActionDemo] Ignore attack finished notify from mismatched animation. Ability=%s ExpectedMontage=%s EventSource=%s"),
			*GetNameSafe(GetClass()),
			*GetNameSafe(ActionData->AttackMontage),
			*GetNameSafe(EventSourceObject));
		return;
	}

	bAttackFinishedReceived = true;
	K2_OnAttackFinished();
	EndAbility(this->CurrentSpecHandle, GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
}

void UADGameplayAbility_AttackBase::HandleAttackMontageCompleted()
{
	if (bIsAbilityEnding || !IsRegisteredActionCurrent())
	{
		return;
	}

	if (!bAttackFinishedReceived)
	{
		UE_LOG(
			LogActionDemo,
			Error,
			TEXT("[ActionDemo] Attack montage completed without AD Attack Finished notify. Ability=%s Montage=%s ActionTag=%s. Ability will remain active until cancelled."),
			*GetNameSafe(GetClass()),
			*GetNameSafe(ActionData != nullptr ? ActionData->AttackMontage : nullptr),
			*AbilityTag.ToString());
	}
}

void UADGameplayAbility_AttackBase::HandleAttackMontageAborted()
{
	if (bIsAbilityEnding || bHandlingAerialLanding || !IsRegisteredActionCurrent())
	{
		return;
	}

	EndAbility(this->CurrentSpecHandle, GetCurrentActorInfo(), GetCurrentActivationInfo(), true, true);
}
