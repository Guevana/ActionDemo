#pragma once

#include "CoreMinimal.h"
#include "ADEnemyHitReactionTypes.generated.h"

/** StateTree 可见的宏观受击模式。内部步骤完全由受击组件推进。 */
UENUM(BlueprintType)
enum class EADEnemyHitReactionMode : uint8
{
	None,
	Ground,
	Air
};

/** 仅用于运行时诊断与自动化测试，不是 StateTree 的写入口。 */
UENUM(BlueprintType)
enum class EADEnemyHitReactionStep : uint8
{
	None,
	GroundHit,
	GroundLanding,
	GroundDown,
	GroundGetUp,
	AirHit,
	AirFalling,
	AirLanding,
	AirGroundedWait,
	AirGetUp,
	AirRising
};

USTRUCT(BlueprintType)
struct FADEnemyHitReactionSnapshot
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Enemy|HitReaction")
	EADEnemyHitReactionMode ActiveMode = EADEnemyHitReactionMode::None;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Enemy|HitReaction")
	EADEnemyHitReactionStep ActiveStep = EADEnemyHitReactionStep::None;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Enemy|HitReaction")
	int32 ReactionSerial = 0;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Enemy|HitReaction")
	int32 GroundHitCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Enemy|HitReaction")
	bool bActionFrozen = false;

	bool IsActive() const { return ActiveMode != EADEnemyHitReactionMode::None; }
};
