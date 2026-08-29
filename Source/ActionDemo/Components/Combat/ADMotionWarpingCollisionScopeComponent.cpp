#include "Components/Combat/ADMotionWarpingCollisionScopeComponent.h"

#include "Character/Enemy/ADEnemyCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "RootMotionModifier.h"

UADMotionWarpingCollisionScopeComponent::UADMotionWarpingCollisionScopeComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UADMotionWarpingCollisionScopeComponent::BeginWarpScope(
	URootMotionModifier* Modifier,
	bool bIgnoreEnemyCollision)
{
	if (Modifier == nullptr || GetOwner() == nullptr)
	{
		return;
	}

	const TObjectKey<URootMotionModifier> ModifierKey(Modifier);
	if (WarpScopes.Contains(ModifierKey))
	{
		return;
	}

	FWarpScope& Scope = WarpScopes.Add(ModifierKey);
	Scope.bIgnoreEnemyCollision = bIgnoreEnemyCollision;
	if (!bIgnoreEnemyCollision)
	{
		return;
	}

	AddExistingEnemiesToScope(ModifierKey);
	if (!ActorSpawnedHandle.IsValid() && GetWorld() != nullptr)
	{
		ActorSpawnedHandle = GetWorld()->AddOnActorSpawnedHandler(
			FOnActorSpawned::FDelegate::CreateUObject(this, &ThisClass::HandleActorSpawned));
	}
}

void UADMotionWarpingCollisionScopeComponent::EndWarpScope(URootMotionModifier* Modifier)
{
	if (Modifier == nullptr)
	{
		return;
	}

	const TObjectKey<URootMotionModifier> ModifierKey(Modifier);
	FWarpScope* Scope = WarpScopes.Find(ModifierKey);
	if (Scope == nullptr)
	{
		return;
	}

	TArray<TWeakObjectPtr<AADEnemyCharacter>> Enemies = Scope->IgnoredEnemies.Array();
	for (const TWeakObjectPtr<AADEnemyCharacter>& Enemy : Enemies)
	{
		ReleaseEnemyFromScope(Enemy.Get());
	}
	WarpScopes.Remove(ModifierKey);

	if (WarpScopes.IsEmpty() && ActorSpawnedHandle.IsValid() && GetWorld() != nullptr)
	{
		GetWorld()->RemoveOnActorSpawnedHandler(ActorSpawnedHandle);
		ActorSpawnedHandle.Reset();
	}
}

void UADMotionWarpingCollisionScopeComponent::ResetWarpScopes()
{
	TArray<TObjectKey<URootMotionModifier>> ModifierKeys;
	WarpScopes.GetKeys(ModifierKeys);
	for (const TObjectKey<URootMotionModifier>& ModifierKey : ModifierKeys)
	{
		if (URootMotionModifier* Modifier = ModifierKey.ResolveObjectPtr())
		{
			EndWarpScope(Modifier);
			continue;
		}

		FWarpScope* Scope = WarpScopes.Find(ModifierKey);
		if (Scope != nullptr)
		{
			TArray<TWeakObjectPtr<AADEnemyCharacter>> Enemies = Scope->IgnoredEnemies.Array();
			for (const TWeakObjectPtr<AADEnemyCharacter>& Enemy : Enemies)
			{
				ReleaseEnemyFromScope(Enemy.Get());
			}
		}
		WarpScopes.Remove(ModifierKey);
	}

	if (ActorSpawnedHandle.IsValid() && GetWorld() != nullptr)
	{
		GetWorld()->RemoveOnActorSpawnedHandler(ActorSpawnedHandle);
		ActorSpawnedHandle.Reset();
	}
}

void UADMotionWarpingCollisionScopeComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ResetWarpScopes();
	Super::EndPlay(EndPlayReason);
}

void UADMotionWarpingCollisionScopeComponent::AddExistingEnemiesToScope(TObjectKey<URootMotionModifier> ModifierKey)
{
	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<AADEnemyCharacter> It(World); It; ++It)
		{
			AddEnemyToScope(*It, ModifierKey);
		}
	}
}

void UADMotionWarpingCollisionScopeComponent::AddEnemyToScope(AADEnemyCharacter* Enemy, TObjectKey<URootMotionModifier> ModifierKey)
{
	FWarpScope* Scope = WarpScopes.Find(ModifierKey);
	UCapsuleComponent* OwnerCapsule = GetOwner() != nullptr ? GetOwner()->FindComponentByClass<UCapsuleComponent>() : nullptr;
	UCapsuleComponent* EnemyCapsule = Enemy != nullptr ? Enemy->GetCapsuleComponent() : nullptr;
	if (Scope == nullptr || !Scope->bIgnoreEnemyCollision || Enemy == nullptr || Enemy == GetOwner()
		|| OwnerCapsule == nullptr || EnemyCapsule == nullptr || Scope->IgnoredEnemies.Contains(Enemy))
	{
		return;
	}

	Scope->IgnoredEnemies.Add(Enemy);
	FEnemyIgnoreState& State = EnemyIgnoreStates.FindOrAdd(Enemy);
	if (State.ReferenceCount++ > 0)
	{
		return;
	}

	const TArray<AActor*> OwnerIgnoredActors = OwnerCapsule->CopyArrayOfMoveIgnoreActors();
	State.bOwnerAlreadyIgnoredEnemy = OwnerIgnoredActors.Contains(Enemy);
	const TArray<AActor*> EnemyIgnoredActors = EnemyCapsule->CopyArrayOfMoveIgnoreActors();
	State.bEnemyAlreadyIgnoredOwner = EnemyIgnoredActors.Contains(GetOwner());
	if (!State.bOwnerAlreadyIgnoredEnemy)
	{
		OwnerCapsule->IgnoreActorWhenMoving(Enemy, true);
	}
	if (!State.bEnemyAlreadyIgnoredOwner)
	{
		EnemyCapsule->IgnoreActorWhenMoving(GetOwner(), true);
	}
}

void UADMotionWarpingCollisionScopeComponent::ReleaseEnemyFromScope(AADEnemyCharacter* Enemy)
{
	FEnemyIgnoreState* State = EnemyIgnoreStates.Find(Enemy);
	UCapsuleComponent* OwnerCapsule = GetOwner() != nullptr ? GetOwner()->FindComponentByClass<UCapsuleComponent>() : nullptr;
	UCapsuleComponent* EnemyCapsule = Enemy != nullptr ? Enemy->GetCapsuleComponent() : nullptr;
	if (State == nullptr || --State->ReferenceCount > 0)
	{
		return;
	}

	if (OwnerCapsule != nullptr && Enemy != nullptr && !State->bOwnerAlreadyIgnoredEnemy)
	{
		OwnerCapsule->IgnoreActorWhenMoving(Enemy, false);
	}
	if (EnemyCapsule != nullptr && GetOwner() != nullptr && !State->bEnemyAlreadyIgnoredOwner)
	{
		EnemyCapsule->IgnoreActorWhenMoving(GetOwner(), false);
	}
	EnemyIgnoreStates.Remove(Enemy);
}

void UADMotionWarpingCollisionScopeComponent::HandleActorSpawned(AActor* SpawnedActor)
{
	if (AADEnemyCharacter* Enemy = Cast<AADEnemyCharacter>(SpawnedActor))
	{
		TArray<TObjectKey<URootMotionModifier>> ModifierKeys;
		WarpScopes.GetKeys(ModifierKeys);
		for (const TObjectKey<URootMotionModifier>& ModifierKey : ModifierKeys)
		{
			AddEnemyToScope(Enemy, ModifierKey);
		}
	}
}
