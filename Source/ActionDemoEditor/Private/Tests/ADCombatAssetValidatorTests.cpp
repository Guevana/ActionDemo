#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/Abilities/ADGameplayAbility.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_Dodge.h"
#include "AbilitySystem/Attributes/ADBaseAttributeSet.h"
#include "AbilitySystem/Data/ADAbilitySet.h"
#include "AbilitySystem/Data/ADCombatActionData.h"
#include "Animation/AnimMontage.h"
#include "Character/Data/ADCharacterDefinition.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Input/Data/ADInputConfigData.h"
#include "InputAction.h"
#include "Misc/DataValidation.h"
#include "UObject/Package.h"
#include "Validation/ADCombatAssetValidators.h"

namespace
{
struct FADValidationResult
{
	EDataValidationResult Result = EDataValidationResult::NotValidated;
	uint32 Errors = 0;
	uint32 Warnings = 0;
};

FADValidationResult RunValidator(UEditorValidatorBase* Validator, UObject* Asset)
{
	FDataValidationContext Context;
	const FAssetData AssetData(Asset);
	FADValidationResult Result;
	Result.Result = Validator->ValidateLoadedAsset(AssetData, Asset, Context);
	Result.Errors = Context.GetNumErrors();
	Result.Warnings = Context.GetNumWarnings();
	return Result;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FADCombatAssetValidatorInjectionTest,
	"ActionDemo.Validation.DeliberateMisconfiguration",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FADCombatAssetValidatorInjectionTest::RunTest(const FString& Parameters)
{
	{
		UADCombatActionData* ActionData = NewObject<UADCombatActionData>();
		ActionData->AttackMontage = NewObject<UAnimMontage>(ActionData);
		ActionData->bAutoPlayMontage = true;

		const FADValidationResult Result = RunValidator(NewObject<UADAssetValidator_CombatAction>(), ActionData);
		TestEqual(TEXT("ActionData 注错应判定 Invalid"), Result.Result, EDataValidationResult::Invalid);
		TestTrue(TEXT("缺完成通知应产生 Error"), Result.Errors >= 1);
	}

	{
		UADCombatActionData* ActionData = NewObject<UADCombatActionData>();
		const FADValidationResult Result = RunValidator(NewObject<UADAssetValidator_CombatAction>(), ActionData);
		TestEqual(TEXT("只有 Warning 的 ActionData 仍应判定 Valid"), Result.Result, EDataValidationResult::Valid);
		TestTrue(TEXT("空取消规则列表应产生 Warning"), Result.Warnings >= 1);
	}

	{
		UADInputConfigData* InputConfig = NewObject<UADInputConfigData>();
		InputConfig->MappingContexts.AddDefaulted();
		const FADValidationResult Result = RunValidator(NewObject<UADAssetValidator_InputConfig>(), InputConfig);
		TestEqual(TEXT("空 MappingContext 应判定 Invalid"), Result.Result, EDataValidationResult::Invalid);
		TestTrue(TEXT("空 MappingContext 应产生 Error"), Result.Errors >= 1);
	}

	{
		UADInputConfigData* InputConfig = NewObject<UADInputConfigData>();
		FADAbilityInputBinding Binding;
		Binding.InputAction = NewObject<UInputAction>(InputConfig);
		Binding.InputTag = FGameplayTag::RequestGameplayTag(TEXT("Input.Dodge"));
		InputConfig->AbilityInputBindings.Add(Binding);
		InputConfig->AbilityInputBindings.Add(Binding);
		const FADValidationResult Result = RunValidator(NewObject<UADAssetValidator_InputConfig>(), InputConfig);
		TestEqual(TEXT("重复 InputTag 只产生 Warning"), Result.Result, EDataValidationResult::Valid);
		TestTrue(TEXT("重复 InputTag 应产生 Warning"), Result.Warnings >= 1);
	}

	{
		UPackage* PlayerPackage = CreatePackage(TEXT("/Game/ActionDemo/Characters/Feixue/Tests/GA_InvalidEnemyReference"));
		UBlueprintGeneratedClass* PlayerAbilityClass = NewObject<UBlueprintGeneratedClass>(PlayerPackage, TEXT("GA_InvalidEnemyReference_C"));
		PlayerAbilityClass->SetSuperStruct(UADGameplayAbility::StaticClass());
		UPackage* EnemyPackage = CreatePackage(TEXT("/Game/ActionDemo/Enemies/Tests/DA_InvalidEnemyDefinition"));
		UADCharacterDefinition* Definition = NewObject<UADCharacterDefinition>(EnemyPackage, TEXT("DA_InvalidEnemyDefinition"));
		Definition->AttributeSetClass = UADBaseAttributeSet::StaticClass();
		UADAbilitySet* AbilitySet = NewObject<UADAbilitySet>(Definition);
		FADAbilitySetAbility AbilityEntry;
		AbilityEntry.AbilityClass = PlayerAbilityClass;
		AbilitySet->Abilities.Add(AbilityEntry);
		Definition->AbilitySets.Add(AbilitySet);

		const FADValidationResult Result = RunValidator(NewObject<UADAssetValidator_CharacterDefinition>(), Definition);
		TestEqual(TEXT("敌人 Definition 跨玩家目录引用应判定 Invalid"), Result.Result, EDataValidationResult::Invalid);
		TestTrue(TEXT("敌人 Definition 跨玩家目录引用应产生 Error"), Result.Errors >= 1);
	}

	{
		UADCharacterDefinition* Definition = NewObject<UADCharacterDefinition>();
		UADInputConfigData* InputConfig = NewObject<UADInputConfigData>(Definition);
		FADAbilityInputBinding DirectBinding;
		DirectBinding.InputAction = NewObject<UInputAction>(InputConfig);
		DirectBinding.InputTag = FGameplayTag::RequestGameplayTag(TEXT("Input.Dodge"));
		DirectBinding.DispatchMode = EADInputDispatchMode::DirectAbility;
		InputConfig->AbilityInputBindings.Add(DirectBinding);
		Definition->InputConfig = InputConfig;

		const FADValidationResult Result = RunValidator(NewObject<UADAssetValidator_CharacterDefinition>(), Definition);
		TestEqual(TEXT("缺 AttributeSet 和 DirectAbility 授予闭环应判定 Invalid"), Result.Result, EDataValidationResult::Invalid);
		TestTrue(TEXT("Definition 注错应产生两个 Error"), Result.Errors >= 2);
	}

	{
		UADCharacterDefinition* Definition = NewObject<UADCharacterDefinition>();
		Definition->AttributeSetClass = UADBaseAttributeSet::StaticClass();
		UADAbilitySet* AbilitySet = NewObject<UADAbilitySet>(Definition);
		FADAbilitySetAbility AbilityEntry;
		AbilityEntry.AbilityClass = UADGameplayAbility_Dodge::StaticClass();
		AbilitySet->Abilities.Add(AbilityEntry);

		FADAbilitySetActionBinding InvalidActionBinding;
		InvalidActionBinding.ActionTag = FGameplayTag::RequestGameplayTag(TEXT("Ability.CommonAttack.1"));
		InvalidActionBinding.AbilityClass = UADGameplayAbility_Dodge::StaticClass();
		AbilitySet->ActionBindings.Add(InvalidActionBinding);
		Definition->AbilitySets.Add(AbilitySet);

		const FADValidationResult Result = RunValidator(NewObject<UADAssetValidator_CharacterDefinition>(), Definition);
		TestEqual(TEXT("动作映射与 AbilityTag 不一致应判定 Invalid"), Result.Result, EDataValidationResult::Invalid);
		TestTrue(TEXT("错误动作映射应产生 Error"), Result.Errors >= 1);
	}

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
