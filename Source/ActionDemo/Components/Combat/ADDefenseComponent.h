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
	FADDefenseResult TryResolveDefense(float Horizon, float SourceFreezeDuration = 0.f);
	/** 返回实际新增登记的窗口，拒绝重放、过期和跨世界结果；奖励只消费这些窗口。 */
	FADDefenseResult CommitDefenseResult(const FADDefenseResult& Result);
	FADDefenseResult CommitPerfectDodge(const FADDefenseResult& Result, float Scale, float Duration);
	bool IsSuppressed(AADCharacterBase* Source, const FADHitWindowIdentity& Window) const;
	void ResetDefense() { Suppressed.Reset(); }
private:
	UPROPERTY(Transient) TArray<FADPredictedHit> Suppressed;
};
