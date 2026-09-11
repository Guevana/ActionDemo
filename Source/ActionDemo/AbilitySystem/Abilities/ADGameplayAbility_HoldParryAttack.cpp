#include "AbilitySystem/Abilities/ADGameplayAbility_HoldParryAttack.h"
#include "AbilitySystem/Data/ADCombatActionData.h"
#include "Character/Base/ADCharacterBase.h"
#include "Components/Input/ADAbilityQueueComponent.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Components/Combat/ADDefenseComponent.h"
#include "Components/Audio/ADCombatAudioComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"

bool UADGameplayAbility_HoldParryAttack::CanActivateAttackSpecialization(const FGameplayAbilityActorInfo* ActorInfo) const
{
	return ActionData && ActionData->AttackMontage && StartSection != LoopSection && StartSection != EndSection && LoopSection != EndSection
		&& ActionData->AttackMontage->IsValidSectionName(StartSection) && ActionData->AttackMontage->IsValidSectionName(LoopSection)
		&& ActionData->AttackMontage->IsValidSectionName(EndSection);
}
bool UADGameplayAbility_HoldParryAttack::HandleAttackMontageStarted()
{
	auto* Character = Cast<AADCharacterBase>(GetAvatarActorFromActorInfo());
	if (!Character || !GetAttackAnimInstance()) return false;
	const auto State = Character->GetAbilityQueueComponent()->GetHeldInput(InputTag);
	PressSerial = State.Serial; bReleased = !State.bHeld;
	Character->GetAbilityQueueComponent()->OnHeldInputReleased.AddUObject(this, &ThisClass::HandleRelease);
	GetAttackAnimInstance()->Montage_SetNextSection(StartSection, bReleased ? EndSection : LoopSection, ActionData->AttackMontage);
	GetAttackAnimInstance()->Montage_SetNextSection(LoopSection, LoopSection, ActionData->AttackMontage);
	GetAttackAnimInstance()->Montage_SetNextSection(EndSection, NAME_None, ActionData->AttackMontage);
	// 预输入启动前已经松手时，同样直接进入 End，不再等待 Start 播完。
	if (bReleased) GetAttackAnimInstance()->Montage_JumpToSection(EndSection, ActionData->AttackMontage);
	return true;
}
void UADGameplayAbility_HoldParryAttack::HandleRelease(FGameplayTag Tag, uint64 Serial, bool bCancelled)
{
	if (bReleased || Tag != InputTag || Serial != PressSerial || !IsRegisteredActionCurrent() || !IsConfiguredAttackMontageActive()) return;
	bReleased = true;
	if (bCancelled) { CancelAttackFromSpecialization(TEXT("Held input cancelled")); return; }
	UAnimInstance* Anim = GetAttackAnimInstance();
	const FName Section = Anim->Montage_GetCurrentSection(ActionData->AttackMontage);
	if (Section == StartSection)
	{
		// 松手立即结束等待；Start 尚未进入弹刀阶段，因此不进行防御判定。
		Anim->Montage_JumpToSection(EndSection, ActionData->AttackMontage);
		return;
	}
	if (Section != LoopSection) return;
	auto* Character = CastChecked<AADCharacterBase>(GetAvatarActorFromActorInfo());
	const auto Result = Character->GetDefenseComponent()->TryResolveDefense(ParryPredictionHorizon, ParryFreezeDuration);
	if (Result.bSucceeded)
	{
		AttackWarpTarget = Result.Hits[0].Source;
		Character->GetCombatComponent()->SetCurrentActionTarget(RegisteredActionSerial, Result.Hits[0].Source);
		Character->GetCombatAudioComponent()->PlayDefenseSuccess(ActionData->CombatAudioProfile, ParrySuccessEventId);
	}
	Anim->Montage_JumpToSection(EndSection, ActionData->AttackMontage);
}
bool UADGameplayAbility_HoldParryAttack::CanConsumeAttackFinishedEvent(const FGameplayEventData& Payload) const
{
	return GetAttackAnimInstance() && GetAttackAnimInstance()->Montage_GetCurrentSection(ActionData->AttackMontage) == EndSection;
}
void UADGameplayAbility_HoldParryAttack::CleanupAttackSpecialization(bool bWasCancelled)
{
	if (auto* Character = Cast<AADCharacterBase>(GetAvatarActorFromActorInfo())) Character->GetAbilityQueueComponent()->OnHeldInputReleased.RemoveAll(this);
	PressSerial = 0; bReleased = false;
	Super::CleanupAttackSpecialization(bWasCancelled);
}
