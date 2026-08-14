#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/ADAbilitySystemComponent.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_Dodge.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_Jump.h"
#include "AbilitySystem/Data/ADAbilitySet.h"
#include "Character/Base/ADCharacterBase.h"
#include "Character/Data/ADCharacterDefinition.h"
#include "AbilitySystem/Attributes/ADBaseAttributeSet.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FADDodgeMontageSelectionTest,
	"ActionDemo.AbilitySystem.DodgeMontageSelection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FADDodgeMontageSelectionTest::RunTest(const FString& Parameters)
{
	const FVector PendingDirection = UADGameplayAbility_Dodge::ResolveDodgeInputDirection(
		FVector(3.0f, 4.0f, 7.0f),
		FVector(-1.0f, 0.0f, 0.0f));
	TestTrue(
		TEXT("当前帧 Pending 输入有效时应优先使用并归一化水平分量"),
		PendingDirection.Equals(FVector(0.6f, 0.8f, 0.0f)));

	const FVector LastDirection = UADGameplayAbility_Dodge::ResolveDodgeInputDirection(
		FVector::ZeroVector,
		FVector(0.0f, -5.0f, 2.0f));
	TestTrue(
		TEXT("Pending 输入已被移动组件消费时应回退到 LastMovementInputVector"),
		LastDirection.Equals(FVector(0.0f, -1.0f, 0.0f)));
	TestTrue(
		TEXT("当前与上一移动输入都为空时应保持零向量"),
		UADGameplayAbility_Dodge::ResolveDodgeInputDirection(FVector::ZeroVector, FVector::ZeroVector).IsNearlyZero());

	TestEqual(
		TEXT("有移动输入的普通闪避应选择前向 Montage"),
		UADGameplayAbility_Dodge::ResolveDodgeMontageType(true, false),
		EADDodgeMontageType::NormalForward);
	TestEqual(
		TEXT("无移动输入的普通闪避应选择后向 Montage"),
		UADGameplayAbility_Dodge::ResolveDodgeMontageType(false, false),
		EADDodgeMontageType::NormalBackward);
	TestEqual(
		TEXT("有移动输入的完美闪避应选择前向 Montage"),
		UADGameplayAbility_Dodge::ResolveDodgeMontageType(true, true),
		EADDodgeMontageType::PerfectForward);
	TestEqual(
		TEXT("无移动输入的完美闪避应选择后向 Montage"),
		UADGameplayAbility_Dodge::ResolveDodgeMontageType(false, true),
		EADDodgeMontageType::PerfectBackward);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FADJumpMontageSelectionTest,
	"ActionDemo.AbilitySystem.JumpMontageSelection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FADJumpMontageSelectionTest::RunTest(const FString& Parameters)
{
	TestTrue(
		TEXT("有效 Pending 输入应优先决定前跳方向"),
		UADGameplayAbility_Jump::ResolveJumpInputDirection(
			FVector(3.0f, 4.0f, 2.0f), FVector(-2.0f, 0.0f, 0.0f), FVector::ZeroVector)
			.Equals(FVector(0.6f, 0.8f, 0.0f)));
	TestTrue(
		TEXT("Pending 小于阈值时应回退上一帧移动输入"),
		UADGameplayAbility_Jump::ResolveJumpInputDirection(
			FVector(0.01f, 0.0f, 0.0f), FVector(0.0f, -2.0f, 4.0f), FVector::ZeroVector, 0.1f)
			.Equals(FVector(0.0f, -1.0f, 0.0f)));
	TestTrue(
		TEXT("输入向量均被消费时应回退当前加速度"),
		UADGameplayAbility_Jump::ResolveJumpInputDirection(
			FVector::ZeroVector, FVector::ZeroVector, FVector(5.0f, 0.0f, 9.0f))
			.Equals(FVector::ForwardVector));
	TestTrue(
		TEXT("没有移动输入时应返回零方向"),
		UADGameplayAbility_Jump::ResolveJumpInputDirection(
			FVector::ZeroVector, FVector::ZeroVector, FVector::ZeroVector).IsNearlyZero());
	TestEqual(
		TEXT("有移动输入应选择前跳 Montage"),
		UADGameplayAbility_Jump::ResolveJumpMontageType(true),
		EADJumpMontageType::Forward);
	TestEqual(
		TEXT("没有移动输入应选择原地跳 Montage"),
		UADGameplayAbility_Jump::ResolveJumpMontageType(false),
		EADJumpMontageType::Standing);
	return true;
}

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FADCharacterDefinitionAssemblyTest,
	"ActionDemo.Character.CharacterDefinitionAssembly",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FADCharacterDefinitionAssemblyTest::RunTest(const FString& Parameters)
{
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("应能创建 Definition 装配测试 World"), TestWorld))
	{
		return false;
	}

	AADCharacterBase* Character = TestWorld->SpawnActor<AADCharacterBase>();
	if (!TestNotNull(TEXT("应能生成 Definition 装配测试角色"), Character))
	{
		TestWorld->DestroyWorld(false);
		return false;
	}

	UADAbilitySet* AbilitySet = NewObject<UADAbilitySet>();
	FADAbilitySetAbility AbilityEntry;
	AbilityEntry.AbilityClass = UADGameplayAbility_Dodge::StaticClass();
	AbilitySet->Abilities.Add(AbilityEntry);

	UADCharacterDefinition* Definition = NewObject<UADCharacterDefinition>();
	Definition->AttributeSetClass = UADBaseAttributeSet::StaticClass();
	Definition->AbilitySets.Add(AbilitySet);

	// 真实路径由 PreInitializeComponents 调用；测试在受控 World 中显式执行同一阶段。
	Character->CharacterDefinition = Definition;
	Character->ConfigureCharacterDefinitionBeforeBeginPlay();
	Character->InitializeAbilityActorInfo();
	Character->AssembleCharacterDefinition();

	UADAbilitySystemComponent* AbilitySystemComponent = Character->GetADAbilitySystemComponent();
	TestTrue(TEXT("Definition 授予后应进入已装配状态"), Character->IsCharacterDefinitionAssembled());
	TestEqual(TEXT("Definition 应通过 AbilitySet 授予一项 Ability"), AbilitySystemComponent->GetActivatableAbilities().Num(), 1);

	Character->DeassembleCharacterDefinition();
	TestFalse(TEXT("反装配后应离开已装配状态"), Character->IsCharacterDefinitionAssembled());
	TestEqual(TEXT("反装配后不应残留 Ability"), AbilitySystemComponent->GetActivatableAbilities().Num(), 0);

	// 新实例的重生/显式重装路径必须稳定，不得累计重复 Spec。
	Character->AssembleCharacterDefinition();
	TestEqual(TEXT("再次装配只能授予一次 Ability"), AbilitySystemComponent->GetActivatableAbilities().Num(), 1);
	Character->DeassembleCharacterDefinition();

	TestWorld->DestroyWorld(false);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
