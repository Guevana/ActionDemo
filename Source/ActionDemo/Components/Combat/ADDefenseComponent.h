#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Components/Combat/ADAttackPredictionComponent.h"
#include "ADDefenseComponent.generated.h"

USTRUCT(BlueprintType)
struct ACTIONDEMO_API FADDefenseResult
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadOnly) bool bSucceeded = false;
	UPROPERTY(BlueprintReadOnly) TArray<FADPredictedHit> Hits;
	UPROPERTY(BlueprintReadOnly) FString FailureReason;
};

UCLASS(ClassGroup=(ActionDemo), meta=(BlueprintSpawnableComponent))
class ACTIONDEMO_API UADDefenseComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UFUNCTION(BlueprintPure, Category="ActionDemo|Defense") FADDefenseResult QueryIncomingHits(float Horizon) const;
	/** 只有完成启动的 Ability 调用；普通 UI 查询不得登记抵消。 */
	FADDefenseResult TryResolveDefense(float Horizon);
	void CommitDefenseResult(const FADDefenseResult& Result);
	bool IsSuppressed(AADCharacterBase* Source, const FADHitWindowIdentity& Window) const;
	void ResetDefense() { Suppressed.Reset(); }
private:
	UPROPERTY(Transient) TArray<FADPredictedHit> Suppressed;
};
