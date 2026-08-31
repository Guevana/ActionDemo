#include "Animation/Notifies/ADAnimNotify_CombatAudio.h"

#include "AbilitySystem/Abilities/ADGameplayAbility_AttackBase.h"
#include "AbilitySystem/Data/ADCombatActionData.h"
#include "Animation/AnimInstance.h"
#include "Character/Base/ADCharacterBase.h"
#include "Components/Audio/ADCombatAudioComponent.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Components/SkeletalMeshComponent.h"

UADAnimNotify_CombatAudio::UADAnimNotify_CombatAudio()
{
}

FString UADAnimNotify_CombatAudio::GetNotifyName_Implementation() const
{
	return EventId == NAME_None
		? TEXT("AD Combat Audio")
		: FString::Printf(TEXT("AD Combat Audio: %s"), *EventId.ToString());
}

void UADAnimNotify_CombatAudio::Notify(
	USkeletalMeshComponent* MeshComp,
	UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);

	if (MeshComp == nullptr || Animation == nullptr || EventId == NAME_None)
	{
		return;
	}

	AADCharacterBase* Character = Cast<AADCharacterBase>(MeshComp->GetOwner());
	UADCombatComponent* CombatComponent = Character != nullptr ? Character->GetCombatComponent() : nullptr;
	if (Character == nullptr || CombatComponent == nullptr)
	{
		return;
	}

	// Action Serial 校验：通知只在存在正在执行的动作时有效。
	const FADCombatSnapshot Snapshot = CombatComponent->GetCombatSnapshot();
	if (!Snapshot.bHasActiveAction || Snapshot.CurrentActionAbilityClass == nullptr)
	{
		return;
	}

	const UADGameplayAbility_AttackBase* AttackCDO = Cast<UADGameplayAbility_AttackBase>(Snapshot.CurrentActionAbilityClass->GetDefaultObject());
	if (AttackCDO == nullptr || AttackCDO->ActionData == nullptr)
	{
		return;
	}

	// 来源动画校验：通知必须来自当前动作注册的 Montage，旧动作 Montage 的迟到通知在此被拒绝。
	if (AttackCDO->ActionData->AttackMontage != Animation)
	{
		return;
	}

	// Montage 仍处于活动状态（含 Section 跳转），排除断开/淡出后的残余通知。
	UAnimInstance* AnimInstance = MeshComp->GetAnimInstance();
	if (AnimInstance == nullptr || !AnimInstance->Montage_IsActive(AttackCDO->ActionData->AttackMontage))
	{
		return;
	}

	if (UADCombatAudioComponent* AudioComponent = Character->GetCombatAudioComponent())
	{
		AudioComponent->PlayNotifyEvent(EventId, Animation);
	}
}
