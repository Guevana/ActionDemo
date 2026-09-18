#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "ADAbilityQueueComponent.generated.h"

DECLARE_MULTICAST_DELEGATE_ThreeParams(FADHeldInputReleased, FGameplayTag, uint64, bool);

struct FADHeldInputState { uint64 Serial = 0; bool bHeld = false; bool bDispatched = false; };

/** 一次可被精确校验和消费的 StateTree 预输入快照。 */
USTRUCT(BlueprintType)
struct ACTIONDEMO_API FADBufferedInputSnapshot
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Input")
	FGameplayTag InputTag;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Input")
	bool bHighPriority = false;

	uint64 Revision = 0;

	/** 写入时的单调真实时间，不受 World Time Dilation 影响。 */
	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Input")
	double BufferedAtSeconds = 0.0;

	bool IsValid() const { return InputTag.IsValid() && Revision != 0; }
};

/** 预输入被精确消费时广播；UI 用它把「已入队」转为「已采纳」。 */
DECLARE_MULTICAST_DELEGATE_OneParam(FADBufferedInputConsumed, const FADBufferedInputSnapshot&);

/** StateTree 预输入事实源：只保存最新意图，DirectAbility 不进入此组件。 */
UCLASS(ClassGroup=(ActionDemo), meta=(BlueprintSpawnableComponent))
class ACTIONDEMO_API UADAbilityQueueComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UADAbilityQueueComponent();
	FADHeldInputReleased OnHeldInputReleased;

	/** 仅在 Revision 精确匹配并消费成功时广播；消费方不在此改变缓冲内容。 */
	FADBufferedInputConsumed OnBufferedInputConsumed;
	void PressInput(FGameplayTag Tag);
	/** 每次物理按压只提交一次合格意图；持续 Triggered 不刷新预输入。 */
	bool TryDispatchHeldInput(FGameplayTag Tag);
	void ReleaseInput(FGameplayTag Tag, bool bCancelled);
	void ClearHeldInputs();
	FADHeldInputState GetHeldInput(FGameplayTag Tag) const { return HeldInputs.FindRef(Tag); }

	/** 有效期小于等于零表示不过期。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ActionDemo|Input", meta = (ClampMin = "0.0"))
	double BufferedInputLifetime = 0.35;

	/** 覆盖旧意图并返回新快照。负时间表示使用当前单调时间。 */
	FADBufferedInputSnapshot BufferInputTag(
		const FGameplayTag& InputTag,
		bool bHighPriorityCancelInput = false,
		double CurrentTimeSeconds = -1.0);

	/** 读取仍在有效期内的最新意图。 */
	bool PeekFreshBufferedInput(
		FADBufferedInputSnapshot& OutSnapshot,
		double CurrentTimeSeconds = -1.0) const;

	/** 仅当 Tag 与 Revision 均匹配时消费，绝不清除激活期间写入的新意图。 */
	bool ConsumeBufferedInputIfRevisionMatches(const FADBufferedInputSnapshot& ExpectedSnapshot);

	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Input")
	void ClearBufferedInput();

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Input")
	bool HasBufferedInput() const;

private:
	static double ResolveMonotonicTime(double CurrentTimeSeconds);
	bool IsSnapshotFresh(const FADBufferedInputSnapshot& Snapshot, double CurrentTimeSeconds) const;

	FADBufferedInputSnapshot BufferedInput;
	uint64 NextRevision = 0;
	uint64 NextPressSerial = 0;
	TMap<FGameplayTag, FADHeldInputState> HeldInputs;
};
