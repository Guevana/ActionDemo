#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Components/Combat/ADCombatHitTypes.h"
#include "ADCombatTimeComponent.generated.h"

/** 每个角色唯一的局部时间写入者；请求身份与请求计时均不依赖当前 Montage。 */
UCLASS(ClassGroup=(ActionDemo), BlueprintType, meta=(BlueprintSpawnableComponent))
class ACTIONDEMO_API UADCombatTimeComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UADCombatTimeComponent();
	UFUNCTION(BlueprintCallable, Category="ActionDemo|Time")
	void SetBaseTimeScale(float Scale);
	float GetBaseTimeScale();
	/** 角色有效游戏时间；查询与倍率写入前均结算上一段，支持同帧动作查询。 */
	double GetCharacterTimeSeconds();
	uint64 AcquireSequenceCompensation();
	void UpdateSequenceCompensation(uint64 Handle, float Scale);
	void ReleaseSequenceCompensation(uint64 Handle);
	/** 独立到期的局部减速；使用暂停安全真实时钟，不随动作取消撤销。 */
	uint64 RequestTimedSlow(float Scale, float Duration);
	void ReleaseTimedSlow(uint64 Handle);
	void ResetTimeState();
	void ClearAttackerRequests(int32 ActionSerial);
	UFUNCTION()
	void HandleCombatHitConfirmed(const FADCombatHitEventData& HitData);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;

private:
	struct FRequest
	{
		TWeakObjectPtr<AADCharacterBase> Source;
		TWeakObjectPtr<UAnimNotifyState> Notify;
		int32 Serial = INDEX_NONE;
		int32 Occurrence = 0;
		bool bAttacker = false;
		float Scale = 1.f;
		double ExpiresAt = 0.;
		bool Matches(const FRequest& Other) const;
	};
	void InitializeClock();
	void SettleCharacterClock();
	void ApplyTimeScale();
	void AdvanceHitStopClock(double Now, bool bPaused);
	void AddHitStop(const FADCombatHitEventData& Hit, bool bAttacker);
	void PruneConsumedWindows();
	TArray<FRequest> Requests;
	TArray<FRequest> ConsumedWindows;
	TMap<uint64, float> SequenceCompensations;
	struct FTimedSlow { float Scale = 1.f; double ExpiresAt = 0.; };
	TMap<uint64, FTimedSlow> TimedSlows;
	uint64 NextSlowHandle = 0;
	uint64 NextSequenceHandle = 0;
	float BaseTimeScale = 1.f;
	double LastWorldTime = 0.;
	double CharacterTime = 0.;
	double LastRealTime = 0.;
	double HitStopTime = 0.;
	bool bClockInitialized = false;
	bool bWasPaused = false;
#if WITH_DEV_AUTOMATION_TESTS
	friend class FADCombatTimeRequestsTest;
	friend class FADCombatTimeClockTest;
#endif
};
