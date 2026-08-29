#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UObject/ObjectKey.h"
#include "RootMotionModifier.h"
#include "ADMotionWarpingCollisionScopeComponent.generated.h"

class AADEnemyCharacter;
class URootMotionModifier;

/**
 * 以 Motion Warping Modifier 为生命周期键的碰撞作用域。
 * 只撤销本组件新增的 MoveIgnore 关系，因此不会破坏移动、AI 或其他技能已有的忽略配置。
 */
UCLASS(ClassGroup = (ActionDemo), meta = (BlueprintSpawnableComponent))
class ACTIONDEMO_API UADMotionWarpingCollisionScopeComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UADMotionWarpingCollisionScopeComponent();

	void BeginWarpScope(URootMotionModifier* Modifier, bool bIgnoreEnemyCollision);
	void EndWarpScope(URootMotionModifier* Modifier);

	/** 死亡、EndPlay 等异常路径的兜底回收。 */
	void ResetWarpScopes();

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	struct FEnemyIgnoreState
	{
		int32 ReferenceCount = 0;
		bool bOwnerAlreadyIgnoredEnemy = false;
		bool bEnemyAlreadyIgnoredOwner = false;
	};

	struct FWarpScope
	{
		bool bIgnoreEnemyCollision = false;
		TSet<TWeakObjectPtr<AADEnemyCharacter>> IgnoredEnemies;
	};

	void AddExistingEnemiesToScope(TObjectKey<URootMotionModifier> ModifierKey);
	void AddEnemyToScope(AADEnemyCharacter* Enemy, TObjectKey<URootMotionModifier> ModifierKey);
	void ReleaseEnemyFromScope(AADEnemyCharacter* Enemy);
	void HandleActorSpawned(AActor* SpawnedActor);
	TMap<TObjectKey<URootMotionModifier>, FWarpScope> WarpScopes;
	TMap<TWeakObjectPtr<AADEnemyCharacter>, FEnemyIgnoreState> EnemyIgnoreStates;
	FDelegateHandle ActorSpawnedHandle;
};
