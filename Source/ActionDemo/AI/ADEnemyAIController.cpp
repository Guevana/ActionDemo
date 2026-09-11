#include "AI/ADEnemyAIController.h"
#include "Core/ADLog.h"

#include "Character/Base/ADCharacterBase.h"
#include "Character/Data/ADCharacterDefinition.h"
#include "Character/Enemy/ADEnemyCharacter.h"
#include "Character/Enemy/ADEnemyConfigData.h"
#include "Components/Combat/ADEnemyHitReactionComponent.h"
#include "Components/StateTreeComponent.h"
#include "Components/Target/ADTargetingComponent.h"
#include "GameFramework/Pawn.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AIPerceptionTypes.h"
#include "Perception/AISenseConfig_Sight.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Components/Combat/ADEnemyCombatBehaviorComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

AADEnemyAIController::AADEnemyAIController()
{
	PrimaryActorTick.bCanEverTick = true;

	CombatStateTreeComponent = CreateDefaultSubobject<UStateTreeComponent>(TEXT("CombatStateTreeComponent"));
	CombatStateTreeComponent->SetStartLogicAutomatically(false);

	AIPerceptionComponent = CreateDefaultSubobject<UAIPerceptionComponent>(TEXT("AIPerceptionComponent"));
	SightConfig = CreateDefaultSubobject<UAISenseConfig_Sight>(TEXT("SightConfig"));

	SightConfig->SightRadius = 1800.0f;
	SightConfig->LoseSightRadius = 2200.0f;
	SightConfig->PeripheralVisionAngleDegrees = 75.0f;
	SightConfig->DetectionByAffiliation.bDetectEnemies = true;
	SightConfig->DetectionByAffiliation.bDetectFriendlies = true;
	SightConfig->DetectionByAffiliation.bDetectNeutrals = true;

	AIPerceptionComponent->ConfigureSense(*SightConfig);
	AIPerceptionComponent->SetDominantSense(SightConfig->GetSenseImplementation());
	SetPerceptionComponent(*AIPerceptionComponent);
}

void AADEnemyAIController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (IsControlledEnemyDead())
	{
		StopCombatLogicForDeath();
		return;
	}

	ValidateCombatTarget();
}

void AADEnemyAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	bCombatLogicStoppedForDeath = false;
	const bool bHasRequiredDefinition = ConfigureFromEnemyConfig();

	if (AADEnemyCharacter* EnemyCharacter = GetControlledEnemy())
	{
		EnemyCharacter->OnCharacterDeath.AddUniqueDynamic(this, &AADEnemyAIController::HandleControlledEnemyDeath);
	}

	if (AIPerceptionComponent != nullptr)
	{
		AIPerceptionComponent->OnTargetPerceptionUpdated.AddUniqueDynamic(this, &AADEnemyAIController::HandleTargetPerceptionUpdated);
		AIPerceptionComponent->RequestStimuliListenerUpdate();
	}

	if (bHasRequiredDefinition && CombatStateTreeComponent != nullptr)
	{
		CombatStateTreeComponent->SetComponentTickEnabled(true);
		CombatStateTreeComponent->StartLogic();
	}
}

void AADEnemyAIController::OnUnPossess()
{
	if (auto* Enemy = GetControlledEnemy())
	{
		Enemy->GetEnemyHitReactionComponent()->ReleaseForUnpossess();
		Enemy->GetCombatBehaviorComponent()->ResetBehavior();
	}
	// 死亡停机闩锁随占有关系一起复位，避免绕过 OnPossess 的重占有路径让 AI 永久停机。
	bCombatLogicStoppedForDeath = false;
	ClearCombatTarget();

	if (CombatStateTreeComponent != nullptr)
	{
		CombatStateTreeComponent->StopLogic(TEXT("Enemy unpossessed"));
	}

	if (AIPerceptionComponent != nullptr)
	{
		AIPerceptionComponent->OnTargetPerceptionUpdated.RemoveDynamic(this, &AADEnemyAIController::HandleTargetPerceptionUpdated);
	}

	if (AADEnemyCharacter* EnemyCharacter = GetControlledEnemy())
	{
		EnemyCharacter->OnCharacterDeath.RemoveDynamic(this, &AADEnemyAIController::HandleControlledEnemyDeath);
	}

	Super::OnUnPossess();
}

UStateTreeComponent* AADEnemyAIController::GetCombatStateTreeComponent() const
{
	return CombatStateTreeComponent;
}

AActor* AADEnemyAIController::GetCombatTarget() const
{
	return CombatTarget;
}

bool AADEnemyAIController::HasCombatTarget() const
{
	return IsValid(CombatTarget);
}

float AADEnemyAIController::GetTargetDistance() const
{
	const APawn* ControlledPawn = GetPawn();
	if (ControlledPawn == nullptr || !IsValid(CombatTarget))
	{
		return TNumericLimits<float>::Max();
	}

	return FVector::Distance(ControlledPawn->GetActorLocation(), CombatTarget->GetActorLocation());
}

bool AADEnemyAIController::IsTargetInAttackRange() const
{
	const APawn* ControlledPawn = GetPawn();
	if (ControlledPawn == nullptr || !IsValid(CombatTarget))
	{
		return false;
	}

	return FVector::DistSquared(ControlledPawn->GetActorLocation(), CombatTarget->GetActorLocation()) <= FMath::Square(AttackRange);
}

bool AADEnemyAIController::IsControlledEnemyHitReacting() const
{
	const AADEnemyCharacter* EnemyCharacter = GetControlledEnemy();
	const UADEnemyHitReactionComponent* ReactionComponent =
		EnemyCharacter != nullptr ? EnemyCharacter->GetEnemyHitReactionComponent() : nullptr;
	return ReactionComponent != nullptr && ReactionComponent->GetReactionSnapshot().IsActive();
}

bool AADEnemyAIController::IsControlledEnemyDead() const
{
	const AADEnemyCharacter* EnemyCharacter = GetControlledEnemy();
	return EnemyCharacter != nullptr && EnemyCharacter->IsDead();
}

float AADEnemyAIController::GetAttackRange() const
{
	return AttackRange;
}

float AADEnemyAIController::GetLoseTargetDistance() const
{
	return LoseTargetDistance;
}

void AADEnemyAIController::SetCombatTarget(AActor* NewTarget)
{
	if (NewTarget != nullptr && !IsValidCombatTarget(NewTarget))
	{
		NewTarget = nullptr;
	}

	if (CombatTarget == NewTarget)
	{
		return;
	}

	if (IsValid(CombatTarget))
	{
		CombatTarget->OnDestroyed.RemoveDynamic(this, &AADEnemyAIController::HandleCombatTargetDestroyed);
		if (AADCharacterBase* TargetCharacter = Cast<AADCharacterBase>(CombatTarget))
		{
			TargetCharacter->OnCharacterDeath.RemoveDynamic(this, &AADEnemyAIController::HandleCombatTargetDeath);
		}
	}

	CombatTarget = NewTarget;
	bTargetSensed = NewTarget != nullptr;
	LostSightAt = -1.;

	if (IsValid(CombatTarget))
	{
		CombatTarget->OnDestroyed.AddUniqueDynamic(this, &AADEnemyAIController::HandleCombatTargetDestroyed);
		if (AADCharacterBase* TargetCharacter = Cast<AADCharacterBase>(CombatTarget))
		{
			TargetCharacter->OnCharacterDeath.AddUniqueDynamic(this, &AADEnemyAIController::HandleCombatTargetDeath);
		}
		UE_LOG(LogActionDemo, Log, TEXT("[ActionDemo] Enemy AI target acquired: %s"), *CombatTarget->GetName());
	}
	else
	{
		UE_LOG(LogActionDemo, Log, TEXT("[ActionDemo] Enemy AI target cleared."));
	}

	SyncCombatTargetToPawn();

	// 目标事实变化后立即让 StateTree 从 Root 重新选择；否则无任务的 NoTarget
	// 会一直保持激活，后续感知到目标也无法进入追击/攻击分支。
	if (!UsesCombatTactics() && CombatStateTreeComponent != nullptr && CombatStateTreeComponent->IsRunning() && !bCombatLogicStoppedForDeath)
	{
		CombatStateTreeComponent->RestartLogic();
	}
}

void AADEnemyAIController::ClearCombatTarget()
{
	SetCombatTarget(nullptr);
}

void AADEnemyAIController::HandleTargetPerceptionUpdated(AActor* Actor, FAIStimulus Stimulus)
{
	if (Stimulus.WasSuccessfullySensed() && IsValidCombatTarget(Actor))
	{
		bTargetSensed = true;
		LostSightAt = -1.;
		SetCombatTarget(Actor);
		return;
	}

	if (Actor == CombatTarget)
	{
		if (UsesCombatTactics())
		{
			bTargetSensed = false;
			if (LostSightAt < 0.) LostSightAt = GetWorld()->GetTimeSeconds();
			return;
		}
		ClearCombatTarget();
	}
}

void AADEnemyAIController::HandleCombatTargetDestroyed(AActor* DestroyedActor)
{
	if (DestroyedActor == CombatTarget)
	{
		ClearCombatTarget();
	}
}

void AADEnemyAIController::HandleControlledEnemyDeath(AADCharacterBase* DeadCharacter)
{
	if (DeadCharacter == GetPawn())
	{
		StopCombatLogicForDeath();
	}
}

void AADEnemyAIController::HandleCombatTargetDeath(AADCharacterBase* DeadCharacter)
{
	if (DeadCharacter == CombatTarget)
	{
		ClearCombatTarget();
	}
}

bool AADEnemyAIController::IsValidCombatTarget(const AActor* Actor) const
{
	if (!AADCharacterBase::IsAliveCombatTarget(Actor, GetPawn()))
	{
		return false;
	}

	//TODO 阵营判定目前以“玩家控制”代替，后续接入 GenericTeamId 后替换。
	const APawn* TargetPawn = Cast<APawn>(Actor);
	return TargetPawn != nullptr && TargetPawn->IsPlayerControlled();
}

AADEnemyCharacter* AADEnemyAIController::GetControlledEnemy() const
{
	return Cast<AADEnemyCharacter>(GetPawn());
}

bool AADEnemyAIController::ConfigureFromEnemyConfig()
{
	const AADEnemyCharacter* EnemyCharacter = GetControlledEnemy();
	const UADEnemyConfigData* EnemyConfig = EnemyCharacter != nullptr ? EnemyCharacter->GetEnemyConfig() : nullptr;
	const UADCharacterDefinition* CharacterDefinition = EnemyCharacter != nullptr
		? EnemyCharacter->GetCharacterDefinition()
		: nullptr;
	if (CharacterDefinition == nullptr || CharacterDefinition->CombatStateTree == nullptr)
	{
		UE_LOG(
			LogActionDemo,
			Error,
			TEXT("[ActionDemo] Enemy CharacterDefinition with CombatStateTree is required. Enemy=%s Definition=%s"),
			*GetNameSafe(EnemyCharacter),
			*GetNameSafe(CharacterDefinition));
		return false;
	}

	// Enemy 的 StateTree 归 AIController 持有，不能由 Pawn 组件抢占。
	// 在 OnPossess 启动逻辑之前读取 Definition，仍与玩家同样由 Definition 提供决策资产。
	if (CombatStateTreeComponent != nullptr)
	{
		if (CombatStateTreeComponent->IsRunning())
		{
			CombatStateTreeComponent->StopLogic(TEXT("Reconfigure enemy CharacterDefinition"));
		}
		CombatStateTreeComponent->SetStartLogicAutomatically(false);
		CombatStateTreeComponent->SetStateTree(CharacterDefinition->CombatStateTree);
	}

	if (EnemyConfig != nullptr)
	{
		if (!EnemyConfig->Attacks.IsEmpty())
		{
			auto* MutableEnemy = GetControlledEnemy();
			MutableEnemy->bUseControllerRotationYaw = false;
			MutableEnemy->GetCharacterMovement()->bOrientRotationToMovement = false;
			MutableEnemy->GetCharacterMovement()->bUseControllerDesiredRotation = false;
		}
		AttackRange = EnemyConfig->AttackRange;
		LoseTargetDistance = EnemyConfig->LoseTargetDistance;

		if (SightConfig != nullptr)
		{
			SightConfig->SightRadius = EnemyConfig->SightRadius;
			SightConfig->LoseSightRadius = EnemyConfig->LoseSightRadius;
			SightConfig->PeripheralVisionAngleDegrees = EnemyConfig->PeripheralVisionAngleDegrees;
		}
	}

	if (AIPerceptionComponent != nullptr && SightConfig != nullptr)
	{
		AIPerceptionComponent->ConfigureSense(*SightConfig);
		AIPerceptionComponent->SetDominantSense(SightConfig->GetSenseImplementation());
	}

	if (AADEnemyCharacter* MutableEnemy = GetControlledEnemy())
	{
		if (UADTargetingComponent* TargetingComponent = MutableEnemy->GetTargetingComponent())
		{
			const float TargetingRadius = FMath::Max(LoseTargetDistance, SightConfig != nullptr ? SightConfig->LoseSightRadius : LoseTargetDistance);
			TargetingComponent->SearchRadius = TargetingRadius;
			TargetingComponent->MaxViewAngleDegrees = 180.0f;
			TargetingComponent->bRequireLineOfSight = false;
		}
	}

	return true;
}

void AADEnemyAIController::SyncCombatTargetToPawn() const
{
	const AADEnemyCharacter* EnemyCharacter = GetControlledEnemy();
	if (EnemyCharacter == nullptr || EnemyCharacter->GetTargetingComponent() == nullptr)
	{
		return;
	}

	EnemyCharacter->GetTargetingComponent()->SetCurrentTarget(CombatTarget);
}

void AADEnemyAIController::ValidateCombatTarget()
{
	if (UsesCombatTactics() && LostSightAt >= 0. && GetWorld()->GetTimeSeconds() - LostSightAt >= GetControlledEnemy()->GetEnemyConfig()->TargetMemoryDuration)
	{
		ClearCombatTarget();
		return;
	}
	if (!IsValid(CombatTarget))
	{
		if (CombatTarget != nullptr)
		{
			ClearCombatTarget();
		}
		return;
	}

	if (!IsValidCombatTarget(CombatTarget) || GetTargetDistance() > LoseTargetDistance)
	{
		ClearCombatTarget();
	}
}

bool AADEnemyAIController::UsesCombatTactics() const
{
	const auto* Enemy = GetControlledEnemy();
	return Enemy && Enemy->GetEnemyConfig() && !Enemy->GetEnemyConfig()->Attacks.IsEmpty();
}

bool AADEnemyAIController::HasAttackLineOfSight() const
{
	return IsValid(CombatTarget) && bTargetSensed && LineOfSightTo(CombatTarget);
}

void AADEnemyAIController::StopCombatLogicForDeath()
{
	if (bCombatLogicStoppedForDeath)
	{
		return;
	}

	bCombatLogicStoppedForDeath = true;
	StopMovement();
	ClearCombatTarget();

	if (CombatStateTreeComponent != nullptr)
	{
		CombatStateTreeComponent->StopLogic(TEXT("Controlled enemy died"));
	}

	if (AIPerceptionComponent != nullptr)
	{
		AIPerceptionComponent->ForgetAll();
	}
}
