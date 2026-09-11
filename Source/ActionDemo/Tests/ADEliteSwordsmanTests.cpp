#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"
#include "Misc/DataValidation.h"
#include "Character/Enemy/ADEnemyConfigData.h"
#include "Components/Combat/ADEnemyCombatBehaviorComponent.h"
#include "Core/Tags/ADGameplayTags.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADEliteSelectionTest, "ActionDemo.Enemy.Elite.Selection", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FADEliteSelectionTest::RunTest(const FString& Parameters)
{
	TArray<FADEnemyAttackOption> Options;
	FADEnemyAttackOption A; A.ActionTag = ADGameplayTags::Ability_Enemy_Elite_Probe; A.Weight = 35;
	FADEnemyAttackOption B; B.ActionTag = ADGameplayTags::Ability_Enemy_Elite_Combo2; B.Weight = 20;
	Options.Add(A); Options.Add(B);
	using Behavior = UADEnemyCombatBehaviorComponent;
	TestTrue(TEXT("水平最小距离包含边界，高度不计入水平距离"), Behavior::IsAttackInRange(A, FVector(60,80,120),120));
	TestTrue(TEXT("水平最大距离包含边界"), Behavior::IsAttackInRange(A, FVector(0,260,-120),120));
	TestFalse(TEXT("水平最小距离外"), Behavior::IsAttackInRange(A, FVector(99.9,0,0),120));
	TestFalse(TEXT("水平最大距离外"), Behavior::IsAttackInRange(A, FVector(0,260.1,0),120));
	TestFalse(TEXT("高度差外"), Behavior::IsAttackInRange(A, FVector(160,0,120.1),120));
	TestEqual(TEXT("无候选必须等待"), Behavior::SelectWeighted(Options, {}, {}, .5f), INDEX_NONE);
	TestEqual(TEXT("权重下界"), Behavior::SelectWeighted(Options, {0,1}, {}, 0), 0);
	TestEqual(TEXT("权重上界"), Behavior::SelectWeighted(Options, {0,1}, {}, 1), 1);
	for (float Draw : {0.f,.3f,.7f,1.f})
		TestEqual(TEXT("有替代招式时不能立即重复"), Behavior::SelectWeighted(Options, {0,1}, A.ActionTag, Draw), 1);
	TestEqual(TEXT("唯一候选允许重复"), Behavior::SelectWeighted(Options, {0}, A.ActionTag, .5f), 0);
	TestEqual(TEXT("无效候选索引安全跳过"), Behavior::SelectWeighted(Options, {-1,10,1}, {}, .5f), 1);
	int32 Counts[2] = {};
	for (int32 I = 0; I < 550; ++I) ++Counts[Behavior::SelectWeighted(Options, {0,1}, {}, (I+.5f)/550.f)];
	TestEqual(TEXT("35:20 权重保留"), Counts[0], 350); TestEqual(TEXT("第二招权重"), Counts[1], 200);
	auto* Config = NewObject<UADEnemyConfigData>(); Config->Attacks = Options;
	FDataValidationContext Valid; TestEqual(TEXT("合法配置"), Config->IsDataValid(Valid), EDataValidationResult::Valid);
	Config->Attacks.Add(A); FDataValidationContext Duplicate;
	TestEqual(TEXT("同标签重复配置拒绝"), Config->IsDataValid(Duplicate), EDataValidationResult::Invalid);
	Config->Attacks = Options; Config->Attacks[0].MaxDistance = 99; FDataValidationContext Range;
	TestEqual(TEXT("反向距离范围拒绝"), Config->IsDataValid(Range), EDataValidationResult::Invalid);
	return true;
}
#endif
