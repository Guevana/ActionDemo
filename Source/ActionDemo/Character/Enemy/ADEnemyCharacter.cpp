#include "Character/Enemy/ADEnemyCharacter.h"
#include "Core/ADLog.h"

#include "AbilitySystem/Attributes/ADEnemyAttributeSet.h"
#include "AI/ADEnemyAIController.h"
#include "Character/Enemy/ADEnemyConfigData.h"

AADEnemyCharacter::AADEnemyCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	AIControllerClass = AADEnemyAIController::StaticClass();
	AttributeSetClass = UADEnemyAttributeSet::StaticClass();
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

AADCharacterBase* AADEnemyCharacter::GetLastHitInstigator() const
{
	return LastHitInstigator;
}

UADEnemyAttributeSet* AADEnemyCharacter::GetADEnemyAttributeSet() const
{
	return Cast<UADEnemyAttributeSet>(GetADBaseAttributeSet());
}

void AADEnemyCharacter::ReceiveCombatHit_Implementation(const FADCombatHitEventData& HitData)
{
	LastHitInstigator = HitData.InstigatorCharacter;

	UE_LOG(
		LogActionDemo,
		Log,
		TEXT("[ActionDemo] Enemy hit received. Enemy=%s Instigator=%s Action=%s"),
		*GetName(),
		LastHitInstigator != nullptr ? *LastHitInstigator->GetName() : TEXT("None"),
		*HitData.SourceActionTag.ToString());

	OnEnemyHitReceived.Broadcast(HitData);
}

void AADEnemyCharacter::HandleDeath_Implementation()
{
	const bool bWasDead = IsDead();
	Super::HandleDeath_Implementation();

	if (!bWasDead && IsDead())
	{
		OnEnemyDeath.Broadcast(this);
	}
}
