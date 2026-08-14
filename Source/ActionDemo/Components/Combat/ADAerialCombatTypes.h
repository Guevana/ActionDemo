#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "ADAerialCombatTypes.generated.h"

namespace ADAerialCombat
{
	/** 所有空中高度校准 Notify 与运行时组件共享的固定 Warp Target 名。 */
	inline const FName WarpTargetName = TEXT("AerialAnchor");

	/** 计算本帧为保证最小下落速度需要补充的世界 Z 位移；已有根运动位移会先被扣除。 */
	ACTIONDEMO_API float CalculateSupplementalDescentDistance(
		float PreviousLocationZ, float CurrentLocationZ, float DeltaTime, float MinimumDescentSpeed);
}

UENUM(BlueprintType)
enum class EADAerialActionRole : uint8
{
	None,
	StartCombo,
	ContinueCombo
};

/** 空中动作进入下坠阶段的动画编排方式。 */
UENUM(BlueprintType)
enum class EADAerialDescentMode : uint8
{
	/** 由 AD Aerial Descent 通知把攻击段切换到 Montage 自带的下坠尾段。 */
	NotifyDrivenTail,

	/** 动作启动后立即下坠，在 Loop Section 循环，落地后跳转到 End Section。 */
	ImmediateLoopUntilLanding
};

UENUM(BlueprintType)
enum class EADAerialCombatPhase : uint8
{
	Grounded,
	Eligible,
	Active,
	Handoff,
	Descending,
	LockedUntilLanding
};

/** 单个攻击动作参与空中连段的方式；连段长度与跳转仍由 StateTree 决定。 */
USTRUCT(BlueprintType)
struct FADAerialActionSettings
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Combat|Aerial")
	EADAerialActionRole Role = EADAerialActionRole::None;

	/** 同一离地周期内只允许延续完全相同的连段族，例如 CommonStyle 或 BurstStyle。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Combat|Aerial", meta = (EditCondition = "Role != EADAerialActionRole::None"))
	FGameplayTag ComboFamilyTag;

	/** 动作开始时尝试把 AerialAnchor 写到地面上方的设计高度；失败时保留当前高度播放。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Combat|Aerial", meta = (EditCondition = "Role != EADAerialActionRole::None"))
	bool bNormalizeHeightOnStart = true;

	/** 普通空攻由通知进入下坠；下落攻击可在启动时立即进入循环下坠。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Combat|Aerial", meta = (EditCondition = "Role != EADAerialActionRole::None"))
	EADAerialDescentMode DescentMode = EADAerialDescentMode::NotifyDrivenTail;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Combat|Aerial|Landing Attack",
		meta = (EditCondition = "DescentMode == EADAerialDescentMode::ImmediateLoopUntilLanding"))
	FName StartSectionName = TEXT("Start");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Combat|Aerial|Landing Attack",
		meta = (EditCondition = "DescentMode == EADAerialDescentMode::ImmediateLoopUntilLanding"))
	FName LoopSectionName = TEXT("Loop");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Combat|Aerial|Landing Attack",
		meta = (EditCondition = "DescentMode == EADAerialDescentMode::ImmediateLoopUntilLanding"))
	FName LandingSectionName = TEXT("End");

	bool IsAerialAction() const { return Role != EADAerialActionRole::None; }
	bool UsesImmediateLoopDescent() const { return DescentMode == EADAerialDescentMode::ImmediateLoopUntilLanding; }
	bool RequiresDescentNotify() const { return IsAerialAction() && !UsesImmediateLoopDescent(); }
	FName ResolveMontageStartSection() const { return UsesImmediateLoopDescent() ? StartSectionName : NAME_None; }
};

/** StateTree、Ability 与调试面板读取的不可变空战事实。 */
USTRUCT(BlueprintType)
struct FADAerialCombatSnapshot
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Combat|Aerial")
	EADAerialCombatPhase Phase = EADAerialCombatPhase::Grounded;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Combat|Aerial")
	int32 AirborneCycleSerial = 0;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Combat|Aerial")
	int32 ActiveActionSerial = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Combat|Aerial")
	FGameplayTag ComboFamilyTag;

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Combat|Aerial")
	bool bComboConsumed = false;

	bool IsAerialMovementActive() const;
	bool IsDescendingOrLocked() const;
	bool MatchesComboFamily(const FGameplayTag& FamilyTag) const { return ComboFamilyTag.MatchesTagExact(FamilyTag); }
};

/** 无 World/UObject 的空战状态机，供组件运行时与纯逻辑测试共同使用。 */
class ACTIONDEMO_API FADAerialCombatStateMachine final
{
public:
	const FADAerialCombatSnapshot& GetSnapshot() const { return Snapshot; }
	int32 OpenAirborneOpportunity();
	bool CanBeginAction(const FADAerialActionSettings& Settings) const;
	bool BeginAction(const FADAerialActionSettings& Settings, int32 ActionSerial);
	bool PrepareHandoff(int32 OutgoingActionSerial, const FGameplayTag& IncomingFamilyTag);
	bool BeginDescent(int32 AirborneCycleSerial, int32 ActionSerial);
	bool EndAction(int32 ActionSerial);
	bool AbortHandoff(int32 OutgoingActionSerial);
	int32 ResetComboUsage();
	void Land();
	void ResetToGrounded();

private:
	FADAerialCombatSnapshot Snapshot;
};
