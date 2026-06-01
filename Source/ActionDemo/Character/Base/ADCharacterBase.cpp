#include "Character/Base/ADCharacterBase.h"

#include "AbilitySystem/ADAbilitySystemComponent.h"
#include "AbilitySystem/Attributes/ADBaseAttributeSet.h"
#include "Components/CapsuleComponent.h"
#include "Core/Tags/ADGameplayTags.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameplayEffectTypes.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Components/Combat/ADHitDetectionComponent.h"
#include "Components/Equipment/ADWeaponManagerComponent.h"
#include "Components/Input/ADAbilityQueueComponent.h"
#include "Components/Target/ADTargetingComponent.h"
#include "MotionWarpingComponent.h"

AADCharacterBase::AADCharacterBase(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = false;

	AbilitySystemComponent = CreateDefaultSubobject<UADAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	CombatComponent = CreateDefaultSubobject<UADCombatComponent>(TEXT("CombatComponent"));
	AbilityQueueComponent = CreateDefaultSubobject<UADAbilityQueueComponent>(TEXT("AbilityQueueComponent"));
	TargetingComponent = CreateDefaultSubobject<UADTargetingComponent>(TEXT("TargetingComponent"));
	HitDetectionComponent = CreateDefaultSubobject<UADHitDetectionComponent>(TEXT("HitDetectionComponent"));
	WeaponManagerComponent = CreateDefaultSubobject<UADWeaponManagerComponent>(TEXT("WeaponManagerComponent"));
	MotionWarpingComponent = CreateDefaultSubobject<UMotionWarpingComponent>(TEXT("MotionWarpingComponent"));

	AttributeSet = CreateDefaultSubobject<UADBaseAttributeSet>(TEXT("AttributeSet"));

	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	GetMesh()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
}

void AADCharacterBase::BeginPlay()
{
	Super::BeginPlay();

	InitializeAbilityActorInfo();
	BindAttributeDelegates();
}

UAbilitySystemComponent* AADCharacterBase::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

UADAbilitySystemComponent* AADCharacterBase::GetADAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

UADCombatComponent* AADCharacterBase::GetCombatComponent() const
{
	return CombatComponent;
}

UADAbilityQueueComponent* AADCharacterBase::GetAbilityQueueComponent() const
{
	return AbilityQueueComponent;
}

UADTargetingComponent* AADCharacterBase::GetTargetingComponent() const
{
	return TargetingComponent;
}

UADHitDetectionComponent* AADCharacterBase::GetHitDetectionComponent() const
{
	return HitDetectionComponent;
}

UADWeaponManagerComponent* AADCharacterBase::GetWeaponManagerComponent() const
{
	return WeaponManagerComponent;
}

UMotionWarpingComponent* AADCharacterBase::GetMotionWarpingComponent() const
{
	return MotionWarpingComponent;
}

UADBaseAttributeSet* AADCharacterBase::GetADAttributeSet() const
{
	return AttributeSet;
}

UADBaseAttributeSet* AADCharacterBase::GetADBaseAttributeSet() const
{
	return AttributeSet;
}

AADWeaponBase* AADCharacterBase::GetEquippedWeapon() const
{
	return WeaponManagerComponent != nullptr ? WeaponManagerComponent->GetEquippedWeapon() : nullptr;
}

void AADCharacterBase::SetEquippedWeapon(AADWeaponBase* InWeapon)
{
	if (WeaponManagerComponent != nullptr)
	{
		WeaponManagerComponent->SetEquippedWeapon(InWeapon);
	}
}

bool AADCharacterBase::IsDead() const
{
	return bIsDead;
}

bool AADCharacterBase::IsHitReacting() const
{
	return AbilitySystemComponent != nullptr && AbilitySystemComponent->HasMatchingGameplayTag(ADGameplayTags::State_Hit_React);
}

void AADCharacterBase::InitializeAbilityActorInfo()
{
	if (AbilitySystemComponent != nullptr)
	{
		AbilitySystemComponent->InitAbilityActorInfo(this, this);
	}
}

void AADCharacterBase::BindAttributeDelegates()
{
	if (bAttributeDelegatesBound || AbilitySystemComponent == nullptr || AttributeSet == nullptr)
	{
		return;
	}

	AbilitySystemComponent
		->GetGameplayAttributeValueChangeDelegate(UADBaseAttributeSet::GetHealthAttribute())
		.AddUObject(this, &AADCharacterBase::HandleHealthChanged);
	AbilitySystemComponent
		->GetGameplayAttributeValueChangeDelegate(UADBaseAttributeSet::GetMaxHealthAttribute())
		.AddUObject(this, &AADCharacterBase::HandleMaxHealthChanged);
	AbilitySystemComponent
		->GetGameplayAttributeValueChangeDelegate(UADBaseAttributeSet::GetAttackPowerAttribute())
		.AddUObject(this, &AADCharacterBase::HandleAttackPowerChanged);
	AbilitySystemComponent
		->GetGameplayAttributeValueChangeDelegate(UADBaseAttributeSet::GetDefenseAttribute())
		.AddUObject(this, &AADCharacterBase::HandleDefenseChanged);
	AbilitySystemComponent
		->GetGameplayAttributeValueChangeDelegate(UADBaseAttributeSet::GetToughnessAttribute())
		.AddUObject(this, &AADCharacterBase::HandleToughnessChanged);
	bAttributeDelegatesBound = true;
}

void AADCharacterBase::HandleHealthChanged(const FOnAttributeChangeData& ChangeData)
{
	K2_OnHealthChanged(ChangeData.OldValue, ChangeData.NewValue);

	if (!bIsDead && ChangeData.NewValue <= 0.0f)
	{
		HandleDeath();
	}
}

void AADCharacterBase::HandleMaxHealthChanged(const FOnAttributeChangeData& ChangeData)
{
	K2_OnMaxHealthChanged(ChangeData.OldValue, ChangeData.NewValue);
}

void AADCharacterBase::HandleAttackPowerChanged(const FOnAttributeChangeData& ChangeData)
{
	K2_OnAttackPowerChanged(ChangeData.OldValue, ChangeData.NewValue);
}

void AADCharacterBase::HandleDefenseChanged(const FOnAttributeChangeData& ChangeData)
{
	K2_OnDefenseChanged(ChangeData.OldValue, ChangeData.NewValue);
}

void AADCharacterBase::HandleToughnessChanged(const FOnAttributeChangeData& ChangeData)
{
	K2_OnToughnessChanged(ChangeData.OldValue, ChangeData.NewValue);
}

void AADCharacterBase::HandleDeath_Implementation()
{
	if (bIsDead)
	{
		return;
	}

	bIsDead = true;

	if (AbilitySystemComponent != nullptr)
	{
		AbilitySystemComponent->AddLooseGameplayTag(ADGameplayTags::State_Dead);
		AbilitySystemComponent->CancelAllAbilities();
		AbilitySystemComponent->RemoveLooseGameplayTag(ADGameplayTags::State_Hit_React);
		AbilitySystemComponent->RemoveLooseGameplayTag(ADGameplayTags::Ability_Cancel_Active);
	}

	if (CombatComponent != nullptr)
	{
		CombatComponent->ResetCombatState();
	}

	if (AbilityQueueComponent != nullptr)
	{
		AbilityQueueComponent->ClearBufferedInput();
	}

	if (HitDetectionComponent != nullptr)
	{
		HitDetectionComponent->EndHitWindow();
	}

	if (TargetingComponent != nullptr)
	{
		TargetingComponent->ClearCurrentTarget();
	}

	if (UCharacterMovementComponent* MovementComponent = GetCharacterMovement())
	{
		MovementComponent->StopMovementImmediately();
		MovementComponent->DisableMovement();
	}

	if (AController* OwnerController = GetController())
	{
		OwnerController->StopMovement();
	}

	K2_OnDeath();
	OnCharacterDeath.Broadcast(this);
}
