#include "AbilitySystem/Abilities/ADGameplayAbility_AttackBase.h"
#include "Animation/AnimMontage.h"
#include "Components/Combat/ADDefenseComponent.h"
#include "Character/Enemy/ADEnemyCharacter.h"
#include "Character/Enemy/ADEnemyConfigData.h"
#include "AIController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/Combat/ADEnemyHitReactionComponent.h"
#include "Components/Audio/ADCombatAudioComponent.h"

#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "AbilitySystem/Data/ADCombatActionData.h"
#include "Animation/AnimInstance.h"
#include "Character/Base/ADCharacterBase.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Components/Target/ADTargetingComponent.h"
#include "Core/ADLog.h"
#include "Core/Tags/ADGameplayTags.h"
#include "GameFramework/Character.h"

UADGameplayAbility_AttackBase::UADGameplayAbility_AttackBase()
{
	InputTag = ADGameplayTags::Input_Attack_Light;
	bRequiresActionCancelRule = true;
	ActivationBlockedTags.AddTag(ADGameplayTags::State_Dead);
	ActivationBlockedTags.AddTag(ADGameplayTags::State_Hit_React);
}

bool UADGameplayAbility_AttackBase::CanActivateAbility(
	FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags,
	const FGameplayTagContainer* TargetTags,
	FGameplayTagContainer* OptionalRelevantTags) const
{
	return Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags)
		&& CanActivateAttackSpecialization(ActorInfo);
}

void UADGameplayAbility_AttackBase::ActivateAbility(
	FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	RuntimeDiagnostic.Reset();
	bAttackFinishTaskStarted = false;
	bAttackFinishedReceived = false;
	bIgnoreAttackMontageAbort = false;
	SuccessfulHitRulesAppliedActionSerial = INDEX_NONE;
	AttackMontageTask = nullptr;
	AttackFinishedEventTask = nullptr;
	AttackWarpTarget.Reset();

	if (ActionData == nullptr)
	{
		SetRuntimeDiagnostic(FString::Printf(TEXT("Attack ability %s has no ActionData."), *GetNameSafe(GetClass())));
		UE_LOG(LogActionDemo, Warning, TEXT("[ActionDemo] Attack ability %s has no ActionData."), *GetNameSafe(GetClass()));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	FGameplayTagContainer CommitFailureTags;
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo, &CommitFailureTags))
	{
		SetRuntimeDiagnostic(FString::Printf(
			TEXT("CommitAbility failed. Ability=%s RelevantTags=[%s]"),
			*GetNameSafe(GetClass()), *CommitFailureTags.ToStringSimple()));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	ResolveAttackWarpTarget();
	NotifyAttackStarted();
	if (!IsRegisteredActionCurrent() || !BeginAttackSpecialization())
	{
		SetRuntimeDiagnostic(FString::Printf(
			TEXT("Failed to claim attack runtime context. Ability=%s ActionTag=%s ActionSerial=%d Registered=%s"),
			*GetNameSafe(GetClass()), *AbilityTag.ToString(), RegisteredActionSerial,
			IsRegisteredActionCurrent() ? TEXT("true") : TEXT("false")));
		UE_LOG(LogActionDemo, Warning,
			TEXT("[ActionDemo] Attack specialization failed to claim runtime context. Ability=%s ActionSerial=%d"),
			*GetNameSafe(GetClass()), RegisteredActionSerial);
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (!SuccessfulHitRules.IsEmpty())
	{
		if (AADCharacterBase* Character = Cast<AADCharacterBase>(GetAvatarActorFromActorInfo()))
		{
			if (UADCombatComponent* CombatComponent = Character->GetCombatComponent())
			{
				CombatComponent->OnCombatHitConfirmed.AddUniqueDynamic(
					this, &UADGameplayAbility_AttackBase::HandleCombatHitConfirmed);
			}
		}
	}

	StartAttackFinishedEventTask();
	if (auto* Enemy = Cast<AADEnemyCharacter>(GetAvatarActorFromActorInfo());
		Enemy && Enemy->GetEnemyConfig() && !Enemy->GetEnemyConfig()->Attacks.IsEmpty())
	{
		// 已提交攻击接管运动；之后只消费 Montage 根运动，导航与 Controller 不再追刀。
		if (auto* Controller = Cast<AAIController>(Enemy->GetController()))
		{
			Controller->StopMovement(); Controller->ClearFocus(EAIFocusPriority::Gameplay);
		}
		Enemy->GetCharacterMovement()->StopMovementImmediately();
	}
	const bool bMontageTaskStarted = ActionData->bAutoPlayMontage && PlayAttackMontage();
	if (bIsAbilityEnding)
	{
		return;
	}
	if (!bMontageTaskStarted && RequiresStartedAttackMontage())
	{
		SetRuntimeDiagnostic(FString::Printf(
			TEXT("Required attack montage did not start. Ability=%s Montage=%s ActionSerial=%d"),
			*GetNameSafe(GetClass()), *GetNameSafe(ActionData->AttackMontage), RegisteredActionSerial));
		UE_LOG(LogActionDemo, Error,
			TEXT("[ActionDemo] Specialized attack failed to start its required montage. Ability=%s Montage=%s ActionSerial=%d"),
			*GetNameSafe(GetClass()), *GetNameSafe(ActionData->AttackMontage), RegisteredActionSerial);
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	if (bMontageTaskStarted && !bIsAbilityEnding && !HandleAttackMontageStarted())
	{
		SetRuntimeDiagnostic(FString::Printf(
			TEXT("Attack specialization rejected the started montage. Ability=%s Montage=%s ActionSerial=%d"),
			*GetNameSafe(GetClass()), *GetNameSafe(ActionData->AttackMontage), RegisteredActionSerial));
		UE_LOG(LogActionDemo, Error,
			TEXT("[ActionDemo] Attack specialization rejected the started montage. Ability=%s Montage=%s ActionSerial=%d"),
			*GetNameSafe(GetClass()), *GetNameSafe(ActionData->AttackMontage), RegisteredActionSerial);
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (ActionData->bAutoEndAbility && !bMontageTaskStarted)
	{
		StartAttackTimelineTasks(ActionData->DefaultAttackDuration);
	}
	// 成功启动的招式冷却归战术链路登记：StateTree 走 PlayCombatAbility，直接执行 Ability 的路径不产生冷却。

	if (bMontageTaskStarted && bParryOnStarted && IsRegisteredActionCurrent())
	{
	 auto* Character = Cast<AADCharacterBase>(GetAvatarActorFromActorInfo());
	 if (Character && Character->GetDefenseComponent()->TryResolveDefense(ParryPredictionHorizon, ParryFreezeDuration).bSucceeded)
	  Character->GetCombatAudioComponent()->PlayDefenseSuccess(ActionData->CombatAudioProfile, ParrySuccessEventId);
	}
	K2_OnAbilityActivated();
	K2_OnAttackStarted();
}

void UADGameplayAbility_AttackBase::EndAbility(
	FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility,
	bool bWasCancelled)
{
	if (AADCharacterBase* Character = Cast<AADCharacterBase>(GetAvatarActorFromActorInfo()))
	{
		if (UADCombatComponent* CombatComponent = Character->GetCombatComponent())
		{
			CombatComponent->OnCombatHitConfirmed.RemoveDynamic(
				this, &UADGameplayAbility_AttackBase::HandleCombatHitConfirmed);
		}
	}

	if (bWasCancelled)
	{
		bIgnoreAttackMontageAbort = true;
		StopAttackMontage();
	}

	CleanupAttackSpecialization(bWasCancelled);
	NotifyAttackEnded();
	K2_OnAbilityEnded(bWasCancelled);
	bAttackFinishTaskStarted = false;
	bAttackFinishedReceived = false;
	bIgnoreAttackMontageAbort = false;
	AttackMontageTask = nullptr;
	AttackFinishedEventTask = nullptr;

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

bool UADGameplayAbility_AttackBase::CanActivateAttackSpecialization(const FGameplayAbilityActorInfo* ActorInfo) const
{
	return true;
}

bool UADGameplayAbility_AttackBase::BeginAttackSpecialization()
{
	return true;
}

bool UADGameplayAbility_AttackBase::RequiresStartedAttackMontage() const
{
	const auto* Enemy = Cast<AADEnemyCharacter>(GetAvatarActorFromActorInfo());
	return Enemy && Enemy->GetEnemyConfig() && !Enemy->GetEnemyConfig()->Attacks.IsEmpty();
}

FName UADGameplayAbility_AttackBase::ResolveAttackMontageStartSection() const
{
	return NAME_None;
}

bool UADGameplayAbility_AttackBase::HandleAttackMontageStarted()
{
	return true;
}

bool UADGameplayAbility_AttackBase::CanConsumeAttackFinishedEvent(const FGameplayEventData& Payload) const
{
	return true;
}

void UADGameplayAbility_AttackBase::CleanupAttackSpecialization(bool bWasCancelled)
{
}

bool UADGameplayAbility_AttackBase::ResolveAttackWarpTarget()
{
	AttackWarpTarget.Reset();
	if (ActionData == nullptr || !ActionData->bUpdateLockOnWarpTargetOnCommit)
	{
		return false;
	}

	AADCharacterBase* Character = Cast<AADCharacterBase>(GetAvatarActorFromActorInfo());
	UADTargetingComponent* TargetingComponent = Character != nullptr ? Character->GetTargetingComponent() : nullptr;
	if (Character == nullptr || Character->IsDead() || TargetingComponent == nullptr)
	{
		return false;
	}

	// 镜头锁定始终优先；自由镜头仅查询候选，不改变 CurrentTarget，因而不会启动锁敌镜头或锁敌移动。
	AActor* CameraLockTarget = TargetingComponent->CurrentTarget;
	AActor* ResolvedTarget = ActionData->bUseLockedTargetForWarping
		? CameraLockTarget
		: nullptr;
	if (!IsValidLockOnWarpTarget(CameraLockTarget) && ActionData->bAcquireNearbyTargetForWarping)
	{
		ResolvedTarget = TargetingComponent->FindNearestCombatTarget(ActionData->NearbyTargetWarpingRadius);
	}

	if (!IsValidLockOnWarpTarget(ResolvedTarget))
	{
		return false;
	}

	AttackWarpTarget = ResolvedTarget;
	return true;
}

bool UADGameplayAbility_AttackBase::IsValidLockOnWarpTarget(const AActor* TargetActor) const
{
	const AADCharacterBase* Character = Cast<AADCharacterBase>(GetAvatarActorFromActorInfo());
	return Character != nullptr && AADCharacterBase::IsAliveCombatTarget(TargetActor, Character);
}

void UADGameplayAbility_AttackBase::SetRuntimeDiagnostic(FString&& Diagnostic)
{
	RuntimeDiagnostic = MoveTemp(Diagnostic);
}

void UADGameplayAbility_AttackBase::NotifyAttackStarted()
{
	AADCharacterBase* Character = Cast<AADCharacterBase>(GetAvatarActorFromActorInfo());
	if (Character == nullptr || Character->GetCombatComponent() == nullptr)
	{
		return;
	}

	RegisteredActionSerial = Character->GetCombatComponent()->NotifyActionStartedWithContext(
		AbilityTag,
		GetClass(),
		Cast<AADCharacterBase>(AttackWarpTarget.Get()));
	bCombatStateRegistered = RegisteredActionSerial != INDEX_NONE;
}

void UADGameplayAbility_AttackBase::NotifyAttackEnded()
{
	if (auto* Enemy = Cast<AADEnemyCharacter>(GetAvatarActorFromActorInfo()))
		Enemy->GetEnemyHitReactionComponent()->ClearArmorForAction(RegisteredActionSerial);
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
		this, TEXT("AttackMontage"), ActionData->AttackMontage, 1.0f,
		ResolveAttackMontageStartSection(), false);
	if (AttackMontageTask == nullptr)
	{
		return false;
	}

	AttackMontageTask->OnCompleted.AddDynamic(this, &UADGameplayAbility_AttackBase::HandleAttackMontageCompleted);
	AttackMontageTask->OnInterrupted.AddDynamic(this, &UADGameplayAbility_AttackBase::HandleAttackMontageAborted);
	AttackMontageTask->OnCancelled.AddDynamic(this, &UADGameplayAbility_AttackBase::HandleAttackMontageAborted);
	AttackMontageTask->ReadyForActivation();
	if (!IsRegisteredActionCurrent())
	{
		return false;
	}
	const UAnimInstance* Anim = GetAttackAnimInstance();
	const auto* Instance = Anim ? Anim->GetActiveInstanceForMontage(ActionData->AttackMontage) : nullptr;
	if (!Instance)
	{
		return false;
	}
	auto* Character = CastChecked<AADCharacterBase>(GetAvatarActorFromActorInfo());
	Character->GetCombatComponent()->RegisterActionMontageInstance(RegisteredActionSerial, Instance->GetInstanceID());
	return true;
}

void UADGameplayAbility_AttackBase::StartAttackFinishedEventTask()
{
	AttackFinishedEventTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(
		this, ADGameplayTags::Event_Attack_Finished, nullptr, false, true);
	if (AttackFinishedEventTask != nullptr)
	{
		AttackFinishedEventTask->EventReceived.AddDynamic(this, &UADGameplayAbility_AttackBase::HandleAttackFinishedEvent);
		AttackFinishedEventTask->ReadyForActivation();
	}
	else
	{
		SetRuntimeDiagnostic(FString::Printf(
			TEXT("Failed to create WaitGameplayEvent task. Ability=%s Event=%s ActionSerial=%d"),
			*GetNameSafe(GetClass()), *ADGameplayTags::Event_Attack_Finished.GetTag().ToString(), RegisteredActionSerial));
		UE_LOG(LogActionDemo, Error, TEXT("[ActionDemo] %s"), *RuntimeDiagnostic);
	}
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

void UADGameplayAbility_AttackBase::StartAttackTimelineTasks(float AttackDuration)
{
	if (bIsAbilityEnding || bAttackFinishTaskStarted || AttackDuration <= 0.0f)
	{
		return;
	}

	UAbilityTask_WaitDelay* FinishTask = UAbilityTask_WaitDelay::WaitDelay(this, AttackDuration);
	if (FinishTask != nullptr)
	{
		bAttackFinishTaskStarted = true;
		FinishTask->OnFinish.AddDynamic(this, &UADGameplayAbility_AttackBase::HandleAttackFinished);
		FinishTask->ReadyForActivation();
	}
}

void UADGameplayAbility_AttackBase::FinishAttackFromSpecialization()
{
	if (bIsAbilityEnding || !IsRegisteredActionCurrent())
	{
		return;
	}
	bAttackFinishedReceived = true;
	K2_OnAttackFinished();
	EndAbility(CurrentSpecHandle, GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
}

void UADGameplayAbility_AttackBase::CancelAttackFromSpecialization(FString&& Diagnostic)
{
	if (!bIsAbilityEnding)
	{
		SetRuntimeDiagnostic(Diagnostic.IsEmpty()
			? FString::Printf(TEXT("Attack specialization requested cancellation. Ability=%s ActionSerial=%d"), *GetNameSafe(GetClass()), RegisteredActionSerial)
			: MoveTemp(Diagnostic));
		EndAbility(CurrentSpecHandle, GetCurrentActorInfo(), GetCurrentActivationInfo(), true, true);
	}
}

bool UADGameplayAbility_AttackBase::IsRegisteredActionCurrent() const
{
	const AADCharacterBase* Character = Cast<AADCharacterBase>(GetAvatarActorFromActorInfo());
	return Character != nullptr && Character->GetCombatComponent() != nullptr
		&& RegisteredActionSerial != INDEX_NONE
		&& Character->GetCombatComponent()->IsCurrentActionContext(AbilityTag, RegisteredActionSerial);
}

UAnimInstance* UADGameplayAbility_AttackBase::GetAttackAnimInstance() const
{
	const ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	return Character != nullptr && Character->GetMesh() != nullptr ? Character->GetMesh()->GetAnimInstance() : nullptr;
}

bool UADGameplayAbility_AttackBase::IsConfiguredAttackMontageActive() const
{
	UAnimInstance* AnimInstance = GetAttackAnimInstance();
	return AnimInstance != nullptr && ActionData != nullptr && ActionData->AttackMontage != nullptr
		&& AnimInstance->Montage_IsActive(ActionData->AttackMontage);
}

void UADGameplayAbility_AttackBase::HandleAttackFinished()
{
	FinishAttackFromSpecialization();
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
		UE_LOG(LogActionDemo, Verbose,
			TEXT("[ActionDemo] Ignore attack finished notify from mismatched animation. Ability=%s ExpectedMontage=%s EventSource=%s"),
			*GetNameSafe(GetClass()), *GetNameSafe(ActionData->AttackMontage), *GetNameSafe(EventSourceObject));
		return;
	}

	if (!CanConsumeAttackFinishedEvent(Payload))
	{
		UE_LOG(LogActionDemo, Verbose,
			TEXT("[ActionDemo] Ignore attack finished notify outside specialization completion point. Ability=%s Montage=%s"),
			*GetNameSafe(GetClass()), *GetNameSafe(ActionData->AttackMontage));
		return;
	}
	FinishAttackFromSpecialization();
}

void UADGameplayAbility_AttackBase::HandleAttackMontageCompleted()
{
	if (bIsAbilityEnding || !IsRegisteredActionCurrent())
	{
		return;
	}

	if (!bAttackFinishedReceived)
	{
		SetRuntimeDiagnostic(FString::Printf(
			TEXT("Attack montage completed without AD Attack Finished notify. Ability=%s Montage=%s ActionTag=%s ActionSerial=%d; ability remains active until cancelled."),
			*GetNameSafe(GetClass()), *GetNameSafe(ActionData != nullptr ? ActionData->AttackMontage : nullptr),
			*AbilityTag.ToString(), RegisteredActionSerial));
		UE_LOG(LogActionDemo, Error,
			TEXT("[ActionDemo] Attack montage completed without AD Attack Finished notify. Ability=%s Montage=%s ActionTag=%s. Ability will remain active until cancelled."),
			*GetNameSafe(GetClass()), *GetNameSafe(ActionData != nullptr ? ActionData->AttackMontage : nullptr),
			*AbilityTag.ToString());
	}
}

void UADGameplayAbility_AttackBase::HandleAttackMontageAborted()
{
	if (bIsAbilityEnding || bIgnoreAttackMontageAbort || !IsRegisteredActionCurrent())
	{
		return;
	}
	SetRuntimeDiagnostic(FString::Printf(
		TEXT("Attack montage aborted unexpectedly. Ability=%s Montage=%s ActionTag=%s ActionSerial=%d"),
		*GetNameSafe(GetClass()), *GetNameSafe(ActionData != nullptr ? ActionData->AttackMontage : nullptr),
		*AbilityTag.ToString(), RegisteredActionSerial));
	EndAbility(CurrentSpecHandle, GetCurrentActorInfo(), GetCurrentActivationInfo(), true, true);
}

void UADGameplayAbility_AttackBase::HandleCombatHitConfirmed(const FADCombatHitEventData& HitData)
{
	const AADCharacterBase* Character = Cast<AADCharacterBase>(GetAvatarActorFromActorInfo());
	if (bIsAbilityEnding
		|| !IsMatchingSuccessfulHit(HitData, Character)
		|| !TryClaimSuccessfulHitRulesForCurrentAction())
	{
		return;
	}

	ApplyMechanicRules(SuccessfulHitRules, GetCurrentActorInfo());
}

bool UADGameplayAbility_AttackBase::IsMatchingSuccessfulHit(
	const FADCombatHitEventData& HitData,
	const AADCharacterBase* AvatarCharacter) const
{
	// 命中回调必须同时校验来源角色、ActionTag 与 Serial，隔离迟到投射物和旧动作回调。
	return AvatarCharacter != nullptr
		&& HitData.InstigatorCharacter == AvatarCharacter
		&& HitData.TargetCharacter != nullptr
		&& HitData.SourceActionTag.MatchesTagExact(AbilityTag)
		&& HitData.SourceActionSerial == RegisteredActionSerial
		&& bCombatStateRegistered;
}

bool UADGameplayAbility_AttackBase::TryClaimSuccessfulHitRulesForCurrentAction()
{
	if (RegisteredActionSerial == INDEX_NONE
		|| SuccessfulHitRulesAppliedActionSerial == RegisteredActionSerial)
	{
		return false;
	}

	// 先记录再执行规则，避免 GE 应用期间的重入命中重复结算。
	SuccessfulHitRulesAppliedActionSerial = RegisteredActionSerial;
	return true;
}
