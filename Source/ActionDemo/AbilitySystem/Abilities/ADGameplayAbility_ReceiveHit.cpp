#include "AbilitySystem/Abilities/ADGameplayAbility_ReceiveHit.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystem/ADAbilitySystemComponent.h"
#include "AbilitySystem/Attributes/ADBaseAttributeSet.h"
#include "AbilitySystem/Effects/ADDamageExecutionCalculation.h"
#include "AbilitySystem/Effects/ADGameplayEffect_Damage.h"
#include "Character/Base/ADCharacterBase.h"
#include "Components/Combat/ADCombatHitReceiverInterface.h"
#include "Core/ADLog.h"
#include "Core/Tags/ADGameplayTags.h"
#include "GameplayEffect.h"

UADGameplayAbility_ReceiveHit::UADGameplayAbility_ReceiveHit()
{
	bRetriggerInstancedAbility = true;
	DefaultDamageEffectClass = UADGameplayEffect_Damage::StaticClass();
	ActivationBlockedTags.AddTag(ADGameplayTags::State_Dead);

	FAbilityTriggerData HitTrigger;
	HitTrigger.TriggerTag = ADGameplayTags::Event_Hit_Confirm;
	HitTrigger.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
	AbilityTriggers.Add(HitTrigger);

}

void UADGameplayAbility_ReceiveHit::ActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	const FADDamageResult DamageResult = ApplyDamageEffect(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	if (DamageResult.Request.InstigatorCharacter != nullptr && DamageResult.Request.TargetCharacter != nullptr)
	{
		AADCharacterBase* InstigatorCharacter = DamageResult.Request.InstigatorCharacter;
		InstigatorCharacter->OnDamageResolved.Broadcast(DamageResult);
	}

	if (TriggerEventData != nullptr)
	{
		K2_OnHitReceived(*TriggerEventData, DamageResult.FinalDamage);
	}

	if (DamageResult.bApplied && !DamageResult.bKillingBlow && ActorInfo != nullptr && ActorInfo->AvatarActor.IsValid()
		&& ActorInfo->AvatarActor->GetClass()->ImplementsInterface(UADCombatHitReceiverInterface::StaticClass()))
	{
		const UADCombatHitEventPayload* Payload = TriggerEventData != nullptr
			? Cast<UADCombatHitEventPayload>(TriggerEventData->OptionalObject2.Get())
			: nullptr;
		if (Payload != nullptr)
		{
			FADResolvedCombatHit ResolvedHit;
			ResolvedHit.HitData = Payload->HitData;
			ResolvedHit.DamageResult = DamageResult;
			IADCombatHitReceiverInterface::Execute_ReceiveResolvedCombatHit(ActorInfo->AvatarActor.Get(), ResolvedHit);
		}
	}

	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}

FADDamageResult UADGameplayAbility_ReceiveHit::ApplyDamageEffect(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData) const
{
	FADDamageRequest DamageRequest;
	DamageRequest.TargetCharacter = ActorInfo != nullptr ? Cast<AADCharacterBase>(ActorInfo->AvatarActor.Get()) : nullptr;
	DamageRequest.DamageScale = TriggerEventData != nullptr
		? FMath::Max(0.0f, TriggerEventData->EventMagnitude)
		: 1.0f;

	if (TriggerEventData != nullptr)
	{
		DamageRequest.InstigatorCharacter = const_cast<AADCharacterBase*>(Cast<AADCharacterBase>(TriggerEventData->Instigator.Get()));
		DamageRequest.DamageEffectClass = ResolveDamageEffectClass(TriggerEventData);

		TArray<FGameplayTag> InstigatorTags;
		TriggerEventData->InstigatorTags.GetGameplayTagArray(InstigatorTags);
		if (!InstigatorTags.IsEmpty())
		{
			// BuildHitGameplayEventData 只写入来源动作标签；此处保持事件载荷为事实源。
			DamageRequest.SourceActionTag = InstigatorTags[0];
		}
	}
	else
	{
		DamageRequest.DamageEffectClass = ResolveDamageEffectClass(nullptr);
	}

	FADDamageResult DamageResult;
	DamageResult.Request = DamageRequest;
	if (ActorInfo == nullptr || ActorInfo->AbilitySystemComponent == nullptr)
	{
		return DamageResult;
	}

	UAbilitySystemComponent* TargetASC = ActorInfo->AbilitySystemComponent.Get();
	if (TargetASC->HasMatchingGameplayTag(ADGameplayTags::Status_Invincible) ||
		TargetASC->HasMatchingGameplayTag(ADGameplayTags::State_Dead))
	{
		return DamageResult;
	}

	if (DamageRequest.DamageEffectClass == nullptr)
	{
		UE_LOG(LogActionDemo, Warning, TEXT("[ActionDemo] ReceiveHit has no damage effect class."));
		return DamageResult;
	}

	UAbilitySystemComponent* SourceASC = DamageRequest.InstigatorCharacter != nullptr
		? DamageRequest.InstigatorCharacter->GetADAbilitySystemComponent()
		: nullptr;
	DamageRequest.AttackPower = SourceASC != nullptr
		? SourceASC->GetNumericAttribute(UADBaseAttributeSet::GetAttackPowerAttribute())
		: 0.0f;
	DamageRequest.Defense = TargetASC->GetNumericAttribute(UADBaseAttributeSet::GetDefenseAttribute());
	DamageResult = UADDamageExecutionCalculation::EvaluateDamageRequest(DamageRequest);
	if (!DamageResult.bHasDamage)
	{
		return DamageResult;
	}

	UAbilitySystemComponent* SpecASC = SourceASC != nullptr ? SourceASC : TargetASC;
	FGameplayEffectContextHandle EffectContext = TriggerEventData != nullptr && TriggerEventData->ContextHandle.IsValid()
		? TriggerEventData->ContextHandle
		: SpecASC->MakeEffectContext();
	if (DamageRequest.InstigatorCharacter != nullptr)
	{
		EffectContext.AddInstigator(DamageRequest.InstigatorCharacter, DamageRequest.InstigatorCharacter);
	}

	FGameplayEffectSpecHandle SpecHandle = SpecASC->MakeOutgoingSpec(
		DamageRequest.DamageEffectClass,
		GetAbilityLevel(Handle, ActorInfo),
		EffectContext);
	if (!SpecHandle.IsValid() || !SpecHandle.Data.IsValid())
	{
		return DamageResult;
	}

	SpecHandle.Data->SetSetByCallerMagnitude(ADGameplayTags::Data_DamageAmount, DamageResult.FinalDamage);
	TargetASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());

	DamageResult.bApplied = true;
	DamageResult.bKillingBlow = DamageRequest.TargetCharacter != nullptr && DamageRequest.TargetCharacter->IsDead();
	UE_LOG(
		LogActionDemo,
		Log,
		TEXT("[ActionDemo] ReceiveHit applied resolved damage. Target=%s Effect=%s Damage=%.1f"),
		ActorInfo->AvatarActor.IsValid() ? *ActorInfo->AvatarActor->GetName() : TEXT("None"),
		*GetNameSafe(DamageRequest.DamageEffectClass.Get()),
		DamageResult.FinalDamage);

	return DamageResult;
}

TSubclassOf<UGameplayEffect> UADGameplayAbility_ReceiveHit::ResolveDamageEffectClass(const FGameplayEventData* TriggerEventData) const
{
	if (TriggerEventData != nullptr && TriggerEventData->OptionalObject != nullptr)
	{
		const UClass* OptionalEffectClass = Cast<UClass>(TriggerEventData->OptionalObject.Get());
		if (OptionalEffectClass != nullptr && OptionalEffectClass->IsChildOf(UGameplayEffect::StaticClass()))
		{
			return const_cast<UClass*>(OptionalEffectClass);
		}
	}

	return DefaultDamageEffectClass;
}
