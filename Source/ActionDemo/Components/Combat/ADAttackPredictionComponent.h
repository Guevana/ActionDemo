#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectKey.h"
#include "Components/ActorComponent.h"
#include "Components/Combat/ADAttackPredictionData.h"
#include "ADAttackPredictionComponent.generated.h"

class AADCharacterBase;

USTRUCT(BlueprintType)
struct ACTIONDEMO_API FADPredictedHit
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadOnly) TObjectPtr<AADCharacterBase> Source = nullptr;
	UPROPERTY(BlueprintReadOnly) FADHitWindowIdentity Window;
	UPROPERTY(BlueprintReadOnly) float TimeToImpact = 0;
	UPROPERTY(BlueprintReadOnly) FVector Location = FVector::ZeroVector;
};

/** 攻击实例的预测事实；不执行伤害和防御奖励。 */
UCLASS(ClassGroup=(ActionDemo), meta=(BlueprintSpawnableComponent))
class ACTIONDEMO_API UADAttackPredictionComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UADAttackPredictionComponent();
	void BeginAttack(UADAttackPredictionData* Data, int32 Serial);
	void ResetPrediction();
	/** 追加命中，返回实际模拟步数，便于在不改变组件状态的前提下检查查询开销。 */
	int32 Query(AADCharacterBase* Target, float Horizon, TArray<FADPredictedHit>& Hits, FString& Reason) const;
	FADHitWindowIdentity BeginWindow(UAnimNotifyState* Notify, int32 Serial);
	void EndWindow(const FADHitWindowIdentity& Window);
	bool IsWindowLive(const FADHitWindowIdentity& Window) const;
	bool IsAttackCurrent(int32 Serial) const;
protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
	UPROPERTY(Transient) TObjectPtr<UADAttackPredictionData> ActiveData;
	int32 ActionSerial = INDEX_NONE;
	bool bDataCurrent = false;
	TMap<TObjectKey<UAnimNotifyState>, int32> Occurrences;
	TArray<FADHitWindowIdentity> OpenWindows;
};
