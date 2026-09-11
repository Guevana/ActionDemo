#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Character/Enemy/ADEnemyConfigData.h"
#include "ADEnemyCombatBehaviorComponent.generated.h"

/** 只拥有战斗节奏事实；选招策略由 StateTree 任务执行。 */
UCLASS(ClassGroup=(ActionDemo), meta=(BlueprintSpawnableComponent))
class ACTIONDEMO_API UADEnemyCombatBehaviorComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UADEnemyCombatBehaviorComponent();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
	void RecordStarted(FGameplayTag ActionTag, int32 Serial);
	void ResetBehavior();
	void DelayMovement(float Duration) { RetryAt = Clock + FMath::Max(0.f, Duration); }
	bool CanRetryMovement() const { return Clock >= RetryAt; }
	bool IsReady(FGameplayTag Tag) const;
	double GetBehaviorTime() const { return Clock; }
	FGameplayTag GetLastStartedAction() const { return LastAction; }
	static int32 SelectWeighted(const TArray<FADEnemyAttackOption>& Options, const TArray<int32>& Candidates, FGameplayTag Previous, float UnitRandom);
	static bool IsAttackInRange(const FADEnemyAttackOption& Attack, const FVector& ToTarget, float MaxHeight)
	{
		return !ToTarget.ContainsNaN() && FMath::Abs(ToTarget.Z) <= MaxHeight
			&& ToTarget.SizeSquared2D() >= FMath::Square(Attack.MinDistance)
			&& ToTarget.SizeSquared2D() <= FMath::Square(Attack.MaxDistance);
	}
private:
	TMap<FGameplayTag, double> ReadyAt;
	FGameplayTag LastAction;
	int32 LastSerial = INDEX_NONE;
	double Clock = 0.;
	double RetryAt = 0.;
};
