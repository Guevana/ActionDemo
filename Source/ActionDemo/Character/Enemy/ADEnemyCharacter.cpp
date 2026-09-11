#include "Character/Enemy/ADEnemyCharacter.h"

#include "AbilitySystem/Attributes/ADEnemyAttributeSet.h"
#include "AI/ADEnemyAIController.h"
#include "Character/Enemy/ADEnemyConfigData.h"
#include "Character/Enemy/ADEnemyHitReactionConfigData.h"
#include "Components/Combat/ADEnemyHitReactionComponent.h"
#include "Components/Combat/ADEnemyCombatBehaviorComponent.h"

AADEnemyCharacter::AADEnemyCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	AIControllerClass = AADEnemyAIController::StaticClass();
	AttributeSetClass = UADEnemyAttributeSet::StaticClass();
	EnemyHitReactionComponent = CreateDefaultSubobject<UADEnemyHitReactionComponent>(TEXT("EnemyHitReactionComponent"));
	CombatBehaviorComponent = CreateDefaultSubobject<UADEnemyCombatBehaviorComponent>(TEXT("CombatBehaviorComponent"));
}

void AADEnemyCharacter::BeginPlay()
{
	Super::BeginPlay();
	if (EnemyHitReactionComponent != nullptr)
	{
		EnemyHitReactionComponent->Configure(EnemyHitReactionConfig);
	}
}

void AADEnemyCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	InitializeAbilityActorInfo();
}

UADEnemyConfigData* AADEnemyCharacter::GetEnemyConfig() const
{
	return EnemyConfig;
}

UADEnemyAttributeSet* AADEnemyCharacter::GetADEnemyAttributeSet() const
{
	return Cast<UADEnemyAttributeSet>(GetADBaseAttributeSet());
}

UADEnemyHitReactionComponent* AADEnemyCharacter::GetEnemyHitReactionComponent() const
{
	return EnemyHitReactionComponent;
}

UADEnemyHitReactionConfigData* AADEnemyCharacter::GetEnemyHitReactionConfig() const
{
	return EnemyHitReactionConfig;
}

void AADEnemyCharacter::ReceiveResolvedCombatHit_Implementation(const FADResolvedCombatHit& ResolvedHit)
{
	if (EnemyHitReactionComponent != nullptr)
	{
		EnemyHitReactionComponent->ApplyResolvedHit(ResolvedHit);
	}
}

void AADEnemyCharacter::FreezeCurrentAction_Implementation(const float Duration)
{
	if (EnemyHitReactionComponent != nullptr)
	{
		EnemyHitReactionComponent->FreezeCurrentAction(Duration);
	}
}

void AADEnemyCharacter::HandleDeath_Implementation()
{
	const bool bWasDead = IsDead();
	if (!bWasDead && EnemyHitReactionComponent != nullptr)
	{
		CombatBehaviorComponent->ResetBehavior();
		EnemyHitReactionComponent->ResetReactionState();
	}
	Super::HandleDeath_Implementation();

	if (!bWasDead && IsDead())
	{
		OnEnemyDeath.Broadcast(this);
	}
}
