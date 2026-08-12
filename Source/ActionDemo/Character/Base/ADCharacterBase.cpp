#include "Character/Base/ADCharacterBase.h"

#include "AbilitySystem/ADAbilitySystemComponent.h"
#include "AbilitySystem/Attributes/ADBaseAttributeSet.h"
#include "Character/Data/ADCharacterDefinition.h"
#include "Components/CapsuleComponent.h"
#include "Core/ADLog.h"
#include "Core/Tags/ADGameplayTags.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameplayEffectTypes.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Components/Combat/ADHitDetectionComponent.h"
#include "Components/Equipment/ADWeaponManagerComponent.h"
#include "Components/Input/ADAbilityQueueComponent.h"
#include "Components/State/ADCharacterStateTagComponent.h"
#include "Components/StateTreeComponent.h"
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

void AADCharacterBase::PreInitializeComponents()
{
	Super::PreInitializeComponents();

	// Definition 必须在组件 BeginPlay 前写入：武器生成和 StateTree 自动启动都由组件持有，
	// 若等到 Actor BeginPlay 才配置，会产生已经启动或重复生成的竞态。
	ConfigureCharacterDefinitionBeforeBeginPlay();
}

void AADCharacterBase::BeginPlay()
{
	Super::BeginPlay();

	// InitializeAbilityActorInfo 内部完成属性集注册与属性监听绑定，
	// 必须先于启动 GE 应用，否则启动数值变化（包括直接归零）无人监听。
	InitializeAbilityActorInfo();
	if (UsesCharacterDefinition())
	{
		AssembleCharacterDefinition();
		FinalizeCharacterDefinitionAssembly();
	}
	else
	{
		GrantStartupAbilities();
		ApplyStartupAttributeEffects();
	}
	if (CharacterStateTagComponent != nullptr)
	{
		CharacterStateTagComponent->InitializeStateTags();
	}
}

void AADCharacterBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	DeassembleCharacterDefinition();

	Super::EndPlay(EndPlayReason);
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

UADBaseAttributeSet* AADCharacterBase::GetADBaseAttributeSet() const
{
	return AttributeSet;
}

UADCharacterDefinition* AADCharacterBase::GetCharacterDefinition() const
{
	return CharacterDefinition;
}

bool AADCharacterBase::UsesCharacterDefinition() const
{
	return CharacterDefinition != nullptr;
}

bool AADCharacterBase::IsCharacterDefinitionAssembled() const
{
	return bCharacterDefinitionAssembled;
}

bool AADCharacterBase::IsDead() const
{
	return bIsDead;
}

bool AADCharacterBase::IsAliveCombatTarget(const AActor* Candidate, const AActor* IgnoredActor)
{
	if (!IsValid(Candidate) || Candidate == IgnoredActor)
	{
		return false;
	}

	const AADCharacterBase* CandidateCharacter = Cast<AADCharacterBase>(Candidate);
	return CandidateCharacter != nullptr && !CandidateCharacter->IsDead();
}

bool AADCharacterBase::IsHitReacting() const
{
	return AbilitySystemComponent != nullptr && AbilitySystemComponent->HasMatchingGameplayTag(ADGameplayTags::State_Hit_React);
}

void AADCharacterBase::InitializeAbilityActorInfo()
{
	if (AbilitySystemComponent == nullptr)
	{
		return;
	}

	// InitStats 只执行一次：PossessedBy 与 BeginPlay 双入口都会调用本函数，
	// 重复 InitStats 会重复注册/初始化属性集。
	if (AttributeSet == nullptr)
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
	}

	// ActorInfo 允许重复刷新：Possess 之后 Controller 变化需要同步进 ActorInfo。
	AbilitySystemComponent->InitAbilityActorInfo(this, this);

	// 属性监听在属性集就绪后立即绑定（幂等），保证任何入口后续应用的启动 GE 都能被观察到。
	BindAttributeDelegates();
}

void AADCharacterBase::GrantStartupAbilities()
{
	if (bStartupAbilitiesGranted || !HasAuthority() || GetADAbilitySystemComponent() == nullptr)
	{
		return;
	}

	GrantAbilityClasses(StartupAbilities);
	bStartupAbilitiesGranted = true;
}

void AADCharacterBase::ApplyStartupAttributeEffects()
{
	ApplyEffectClassesToSelf(StartupAttributeEffects);
}

void AADCharacterBase::GrantAbilityClasses(const TArray<TSubclassOf<UADGameplayAbility>>& AbilityClasses)
{
	UADAbilitySystemComponent* ASC = GetADAbilitySystemComponent();
	if (ASC == nullptr)
	{
		return;
	}

	TSet<UClass*> GrantedAbilityClasses;
	for (const TSubclassOf<UADGameplayAbility>& AbilityClass : AbilityClasses)
	{
		UClass* AbilityClassObject = AbilityClass.Get();
		if (AbilityClassObject == nullptr || GrantedAbilityClasses.Contains(AbilityClassObject))
		{
			continue;
		}

		GrantedAbilityClasses.Add(AbilityClassObject);
		FGameplayAbilitySpec AbilitySpec(AbilityClassObject, 1, INDEX_NONE, this);
		ASC->GiveAbility(AbilitySpec);
	}
}

void AADCharacterBase::ApplyEffectClassesToSelf(const TArray<TSubclassOf<UGameplayEffect>>& EffectClasses)
{
	UADAbilitySystemComponent* ASC = GetADAbilitySystemComponent();
	if (ASC == nullptr)
	{
		return;
	}

	for (const TSubclassOf<UGameplayEffect>& EffectClass : EffectClasses)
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

UStateTreeComponent* AADCharacterBase::GetDefinitionStateTreeComponent() const
{
	return nullptr;
}

void AADCharacterBase::ConfigureCharacterDefinitionBeforeBeginPlay()
{
	if (bCharacterDefinitionConfigured || !UsesCharacterDefinition())
	{
		return;
	}

	if (AttributeSet != nullptr && AttributeSet->GetClass() != CharacterDefinition->AttributeSetClass)
	{
		UE_LOG(
			LogActionDemo,
			Error,
			TEXT("[ActionDemo] CharacterDefinition cannot replace an initialized AttributeSet. Character=%s Definition=%s"),
			*GetNameSafe(this),
			*GetNameSafe(CharacterDefinition));
		return;
	}

	if (CharacterDefinition->AttributeSetClass != nullptr)
	{
		AttributeSetClass = CharacterDefinition->AttributeSetClass;
	}

	if (UStateTreeComponent* StateTreeComponent = GetDefinitionStateTreeComponent())
	{
		if (CharacterDefinition->CombatStateTree != nullptr)
		{
			StateTreeComponent->SetStartLogicAutomatically(false);
			StateTreeComponent->SetStateTree(CharacterDefinition->CombatStateTree);
		}
	}

	if (WeaponManagerComponent != nullptr)
	{
		WeaponManagerComponent->ConfigureDefinitionWeaponSpawns(
			CharacterDefinition->WeaponSpawnConfigs,
			CharacterDefinition->InitialWeaponIndex);
	}

	bCharacterDefinitionConfigured = true;
}

void AADCharacterBase::AssembleCharacterDefinition()
{
	if (!UsesCharacterDefinition() || bCharacterDefinitionAssembled || AbilitySystemComponent == nullptr)
	{
		return;
	}

	// Ability/GE 的权威事实属于 ASC；客户端只完成配置和就绪阶段，不能复制授予。
	if (HasAuthority())
	{
		for (const UADAbilitySet* AbilitySet : CharacterDefinition->AbilitySets)
		{
			if (AbilitySet == nullptr)
			{
				continue;
			}

			FADAbilitySetGrantedHandles& GrantedHandles = DefinitionAbilitySetGrantedHandles.AddDefaulted_GetRef();
			AbilitySet->GiveToAbilitySystem(AbilitySystemComponent, GrantedHandles, this);
		}

		for (const FADAbilitySetGameplayEffect& EffectEntry : CharacterDefinition->StartupGameplayEffects)
		{
			if (EffectEntry.GameplayEffectClass == nullptr)
			{
				continue;
			}

			FGameplayEffectContextHandle EffectContext = AbilitySystemComponent->MakeEffectContext();
			EffectContext.AddSourceObject(this);
			const FGameplayEffectSpecHandle SpecHandle = AbilitySystemComponent->MakeOutgoingSpec(
				EffectEntry.GameplayEffectClass,
				FMath::Max(0.0f, EffectEntry.EffectLevel),
				EffectContext);
			if (SpecHandle.IsValid() && SpecHandle.Data.IsValid())
			{
				DefinitionStartupGameplayEffectGrantedHandles.AddGameplayEffectHandle(
					AbilitySystemComponent->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get()));
			}
		}
	}

	bCharacterDefinitionAssembled = true;
}

void AADCharacterBase::FinalizeCharacterDefinitionAssembly()
{
	if (!UsesCharacterDefinition() || !bCharacterDefinitionAssembled)
	{
		return;
	}

	if (UStateTreeComponent* StateTreeComponent = GetDefinitionStateTreeComponent())
	{
		if (CharacterDefinition->CombatStateTree != nullptr && !StateTreeComponent->IsRunning())
		{
			StateTreeComponent->StartLogic();
		}
	}

	if (WeaponManagerComponent != nullptr)
	{
		WeaponManagerComponent->FinalizeDefinitionWeaponSpawns();
	}

	HandleCharacterDefinitionAssemblyReady();
}

void AADCharacterBase::HandleCharacterDefinitionAssemblyReady()
{
}

void AADCharacterBase::DeassembleCharacterDefinition()
{
	if (!bCharacterDefinitionAssembled)
	{
		return;
	}

	if (UStateTreeComponent* StateTreeComponent = GetDefinitionStateTreeComponent())
	{
		if (StateTreeComponent->IsRunning())
		{
			StateTreeComponent->StopLogic(TEXT("CharacterDefinition deassembly"));
		}
	}

	DefinitionStartupGameplayEffectGrantedHandles.TakeFromAbilitySystem(AbilitySystemComponent);
	for (int32 SetIndex = DefinitionAbilitySetGrantedHandles.Num() - 1; SetIndex >= 0; --SetIndex)
	{
		DefinitionAbilitySetGrantedHandles[SetIndex].TakeFromAbilitySystem(AbilitySystemComponent);
	}
	DefinitionAbilitySetGrantedHandles.Reset();
	bCharacterDefinitionAssembled = false;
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
