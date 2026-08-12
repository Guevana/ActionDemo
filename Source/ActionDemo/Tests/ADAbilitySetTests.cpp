#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/ADAbilitySystemComponent.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_Dodge.h"
#include "AbilitySystem/Data/ADAbilitySet.h"
#include "Character/Base/ADCharacterBase.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FADAbilitySetGrantAndRevokeTest,
	"ActionDemo.AbilitySystem.AbilitySetGrantAndRevoke",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FADAbilitySetGrantAndRevokeTest::RunTest(const FString& Parameters)
{
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("应能创建测试 World"), TestWorld))
	{
		return false;
	}

	AADCharacterBase* Character = TestWorld->SpawnActor<AADCharacterBase>();
	if (!TestNotNull(TEXT("应能生成测试角色"), Character))
	{
		TestWorld->DestroyWorld(false);
		return false;
	}

	UADAbilitySystemComponent* AbilitySystemComponent = Character->GetADAbilitySystemComponent();
	AbilitySystemComponent->InitAbilityActorInfo(Character, Character);
	UADAbilitySet* AbilitySet = NewObject<UADAbilitySet>();
	FADAbilitySetAbility AbilityEntry;
	AbilityEntry.AbilityClass = UADGameplayAbility_Dodge::StaticClass();
	AbilitySet->Abilities.Add(AbilityEntry);

	FADAbilitySetGrantedHandles GrantedHandles;
	AbilitySet->GiveToAbilitySystem(AbilitySystemComponent, GrantedHandles, Character);
	TestFalse(TEXT("授予后应保存可回收句柄"), GrantedHandles.IsEmpty());
	TestEqual(TEXT("ASC 应获得一项 Ability"), AbilitySystemComponent->GetActivatableAbilities().Num(), 1);

	GrantedHandles.TakeFromAbilitySystem(AbilitySystemComponent);
	TestTrue(TEXT("回收后句柄集合应清空"), GrantedHandles.IsEmpty());
	TestEqual(TEXT("回收后 ASC 不应保留 Ability"), AbilitySystemComponent->GetActivatableAbilities().Num(), 0);

	// 二次回收必须安全，保证 EndPlay/显式反装配重复进入时幂等。
	GrantedHandles.TakeFromAbilitySystem(AbilitySystemComponent);
	TestTrue(TEXT("重复回收应保持空集合"), GrantedHandles.IsEmpty());

	TestWorld->DestroyWorld(false);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
