#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "ADAerialCombatTypes.generated.h"

UENUM(BlueprintType)
enum class EADAerialEntryPolicy : uint8
{
	StartOnly,
	ContinueOnly,
	StartOrContinue
};

/** 根据当前空战快照解析出的本次动作实际入口。 */
enum class EADAerialResolvedEntry : uint8
{
	Denied,
	Start,
	Continue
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
	EADAerialResolvedEntry ResolveEntry(EADAerialEntryPolicy EntryPolicy, const FGameplayTag& ComboFamilyTag) const;
	bool CanStartAction() const;
	bool CanContinueAction(const FGameplayTag& ComboFamilyTag) const;
	bool BeginAction(EADAerialResolvedEntry ResolvedEntry, const FGameplayTag& ComboFamilyTag, int32 ActionSerial);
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
