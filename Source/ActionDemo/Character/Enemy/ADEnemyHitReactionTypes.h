#pragma once

#include "CoreMinimal.h"
#include "ADEnemyHitReactionTypes.generated.h"

UENUM(BlueprintType)
enum class EADEnemyHitReactionRequestType : uint8
{
	None,
	GroundHit,
	Launch,
	AirHit,
	KnockDown,
	DownedHit
};

UENUM(BlueprintType)
enum class EADEnemyHitReactionPhase : uint8
{
	None,
	GroundHit,
	Airborne,
	AirHit,
	AirSuspended,
	Falling,
	LandingDown,
	Downed,
	DownedHit,
	GettingUp
};

UENUM(BlueprintType)
enum class EADEnemyHitReactionAnimationSignal : uint8
{
	None,
	GroundHitFinished,
	AirHitFinished,
	LandingDownFinished,
	DownedHitFinished,
	GetUpFinished
};

UENUM(BlueprintType)
enum class EADEnemyHitReactionTaskCompletion : uint8
{
	Immediate,
	AnimationSignal,
	ReachedFalling,
	Landed,
	Never
};

USTRUCT(BlueprintType)
struct FADEnemyHitReactionSnapshot
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Enemy|HitReaction")
	EADEnemyHitReactionRequestType PendingRequestType = EADEnemyHitReactionRequestType::None;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Enemy|HitReaction")
	int32 PendingRequestSerial = 0;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Enemy|HitReaction")
	EADEnemyHitReactionPhase ActivePhase = EADEnemyHitReactionPhase::None;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Enemy|HitReaction")
	int32 ActiveReactionSerial = 0;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Enemy|HitReaction")
	int32 AirCycleSerial = 0;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Enemy|HitReaction")
	int32 GroundHitCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Enemy|HitReaction")
	bool bReachedFalling = false;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Enemy|HitReaction")
	bool bLanded = false;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Enemy|HitReaction")
	EADEnemyHitReactionAnimationSignal AnimationSignal = EADEnemyHitReactionAnimationSignal::None;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Enemy|HitReaction")
	bool bActionFrozen = false;

	bool HasReactionWork() const
	{
		return ActivePhase != EADEnemyHitReactionPhase::None
			|| PendingRequestType != EADEnemyHitReactionRequestType::None;
	}

	bool IsAirPhase() const
	{
		return ActivePhase == EADEnemyHitReactionPhase::Airborne
			|| ActivePhase == EADEnemyHitReactionPhase::AirHit
			|| ActivePhase == EADEnemyHitReactionPhase::AirSuspended
			|| ActivePhase == EADEnemyHitReactionPhase::Falling;
	}
};

ACTIONDEMO_API int32 ADGetEnemyHitReactionRequestPriority(EADEnemyHitReactionRequestType RequestType);
