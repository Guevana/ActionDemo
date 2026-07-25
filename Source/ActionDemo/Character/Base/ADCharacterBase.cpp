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
#include "Components/State/ADCharacterStateTagComponent.h"
#include "Components/Target/ADTargetingComponent.h"
#include "MotionWarpingComponent.h"
#include "AbilitySystem/Abilities/ADGameplayAbility.h"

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
	CharacterStateTagComponent = CreateDefaultSubobject<UADCharacterStateTagComponent>(TEXT("CharacterStateTagComponent"));
	MotionWarpingComponent = CreateDefaultSubobject<UMotionWarpingComponent>(TEXT("MotionWarpingComponent"));

	AttributeSetClass = UADBaseAttributeSet::StaticClass();

	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	GetMesh()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
}

void AADCharacterBase::BeginPlay()
{
	Super::BeginPlay();

	InitializeAbilityActorInfo();
	
	GrantStartupAbilities();
	ApplyStartupAttributeEffects();
	if (CharacterStateTagComponent != nullptr)
	{
		CharacterStateTagComponent->InitializeStateTags();
	}
	BindAttributeDelegates();
}

void AADCharacterBase::OnMovementModeChanged(EMovementMode PrevMovementMode, uint8 PreviousCustomMode)
{
	Super::OnMovementModeChanged(PrevMovementMode, PreviousCustomMode);

	if (CharacterStateTagComponent != nullptr)
	{
		CharacterStateTagComponent->HandleMovementModeChanged(PrevMovementMode, PreviousCustomMode);
	}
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

UADCharacterStateTagComponent* AADCharacterBase::GetCharacterStateTagComponent() const
{
	return CharacterStateTagComponent;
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
		TSubclassOf<UADBaseAttributeSet> ResolvedAttributeSetClass = AttributeSetClass;
		if (ResolvedAttributeSetClass == nullptr)
		{
			ResolvedAttributeSetClass = UADBaseAttributeSet::StaticClass();
		}

		const UAttributeSet* RegisteredAttributeSet = AbilitySystemComponent->InitStats(ResolvedAttributeSetClass, nullptr);
		if (UADBaseAttributeSet* RegisteredBaseAttributeSet = const_cast<UADBaseAttributeSet*>(Cast<UADBaseAttributeSet>(RegisteredAttributeSet)))
		{
			AttributeSet = RegisteredBaseAttributeSet;
		}

		AbilitySystemComponent->InitAbilityActorInfo(this, this);
	}
}

void AADCharacterBase::GrantStartupAbilities()
{
	if (bStartupAbilitiesGranted || !HasAuthority()  || GetADAbilitySystemComponent() == nullptr)
	{
		return;
	}

	for (const TSubclassOf<UADGameplayAbility>& AbilityClass : StartupAbilities)
	{
		if (!AbilityClass)
		{
			continue;
		}

		FGameplayAbilitySpec AbilitySpec(AbilityClass, 1, INDEX_NONE, this);
		GetADAbilitySystemComponent()->GiveAbility(AbilitySpec);
	}

	bStartupAbilitiesGranted = true;
}

void AADCharacterBase::ApplyStartupAttributeEffects()
{
	if (GetADAbilitySystemComponent() == nullptr)
	{
		return;
	}

	UADAbilitySystemComponent* ASC = GetADAbilitySystemComponent();
	for (const TSubclassOf<UGameplayEffect>& EffectClass : StartupAttributeEffects)
	{
		if (EffectClass == nullptr)
		{
			continue;
		}

		FGameplayEffectContextHandle EffectContext = ASC->MakeEffectContext();
		EffectContext.AddSourceObject(this);
		FGameplayEffectSpecHandle SpecHandle = ASC->MakeOutgoingSpec(EffectClass, 1.0f, EffectContext);
		if (SpecHandle.IsValid() && SpecHandle.Data.IsValid())
		{
			ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
		}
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
	OnHealthChanged.Broadcast(ChangeData.OldValue, ChangeData.NewValue);

	if (!bIsDead && ChangeData.NewValue <= 0.0f)
	{
		HandleDeath();
	}
}

void AADCharacterBase::HandleMaxHealthChanged(const FOnAttributeChangeData& ChangeData)
{
	OnMaxHealthChanged.Broadcast(ChangeData.OldValue, ChangeData.NewValue);
}

void AADCharacterBase::HandleAttackPowerChanged(const FOnAttributeChangeData& ChangeData)
{
	OnAttackPowerChanged.Broadcast(ChangeData.OldValue, ChangeData.NewValue);
}

void AADCharacterBase::HandleDefenseChanged(const FOnAttributeChangeData& ChangeData)
{
	OnDefenseChanged.Broadcast(ChangeData.OldValue, ChangeData.NewValue);
}

void AADCharacterBase::HandleToughnessChanged(const FOnAttributeChangeData& ChangeData)
{
	OnToughnessChanged.Broadcast(ChangeData.OldValue, ChangeData.NewValue);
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
		if (CharacterStateTagComponent != nullptr)
		{
			CharacterStateTagComponent->MarkDead();
		}
		else
		{
			AbilitySystemComponent->AddLooseGameplayTag(ADGameplayTags::State_Dead);
		}
		AbilitySystemComponent->CancelAllAbilities();
		AbilitySystemComponent->RemoveLooseGameplayTag(ADGameplayTags::State_Hit_React);
		AbilitySystemComponent->RemoveLooseGameplayTag(ADGameplayTags::Window_Combo);
		AbilitySystemComponent->RemoveLooseGameplayTag(ADGameplayTags::Window_Cancel_Action);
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
