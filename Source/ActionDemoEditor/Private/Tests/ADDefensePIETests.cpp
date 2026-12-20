#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Tests/ADCombatPIECommands.h"
#include "Editor.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Character/Player/ADPlayerCharacter.h"
#include "Character/Enemy/ADEnemyCharacter.h"
#include "AI/ADEnemyAIController.h"
#include "AbilitySystem/ADAbilitySystemComponent.h"
#include "AbilitySystem/Attributes/ADFeixueAttributeSet.h"
#include "AbilitySystem/Effects/ADGameplayEffect_CombatStyle.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_AttackBase.h"
#include "AbilitySystem/Data/ADCombatActionData.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Components/Combat/ADDefenseComponent.h"
#include "Components/Combat/ADEnemyHitReactionComponent.h"
#include "Components/Input/ADAbilityQueueComponent.h"
#include "Components/Audio/ADCombatAudioComponent.h"
#include "Components/StateTreeComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
	class FDefensePIEScenario : public IAutomationLatentCommand
	{
	public:
		explicit FDefensePIEScenario(FAutomationTestBase* InTest) : Test(InTest), Deadline(FPlatformTime::Seconds() + 30) {}
		virtual bool Update() override
		{
			UWorld* World = GEditor->PlayWorld;
			if (FPlatformTime::Seconds() > Deadline)
			{
				Test->AddError(FString::Printf(TEXT("Defense PIE phase %d timeout: %s"), Phase, *LastDiagnostic));
				return true;
			}
			if (!World) return false;
			auto* Player = Cast<AADPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(World, 0));
			if (!Player || !Player->IsCharacterDefinitionAssembled() || !Player->GetMesh()->GetAnimInstance()) return false;
			auto* ASC = Player->GetADAbilitySystemComponent();
			auto* Queue = Player->GetAbilityQueueComponent();
			auto* Anim = Player->GetMesh()->GetAnimInstance();
			const auto Trigger = FGameplayTag::RequestGameplayTag(TEXT("Input.Attack.Trigger"));
			const auto Hold = FGameplayTag::RequestGameplayTag(TEXT("Ability.BurstAttack.HoldParry"));
			const auto Pro = FGameplayTag::RequestGameplayTag(TEXT("Ability.BurstAttack.6"));
			auto SendTrigger = [&]() { Queue->PressInput(Trigger); Queue->BufferInputTag(Trigger); Player->GetCombatStateTreeComponent()->SendStateTreeEvent(Trigger); };
			auto Advance = [&]() { ++Phase; Deadline = FPlatformTime::Seconds() + 15; };
			const auto Snapshot = Player->GetCombatComponent()->GetCombatSnapshot();
			const auto States = Player->GetCombatStateTreeComponent()->GetActiveStateNames();
			const bool bIdle = !States.IsEmpty() && States.Last() == FName(TEXT("BurstStyleIdle"));
			const auto Availability = ASC->QueryAbilityAvailabilityByActionTag(Hold);
			LastDiagnostic = FString::Printf(TEXT("Action=%s HoldGranted=%d Available=%d Stage=%d Tags=%s Tree=%s"), *Snapshot.CurrentActionTag.ToString(),
				Availability.bIsGranted, Availability.bMechanicallyAvailable, int32(Availability.FailureStage),
				*Availability.RelevantTags.ToStringSimple(), *Player->GetCombatStateTreeComponent()->GetDebugInfoString());
			if (Phase == 0)
			{
				if (bPrepared)
				{
					// 先让风格事件和落地事实进入 StateTree，再模拟玩家的下一次输入。
					if (!bIdle || World->GetTimeSeconds() < PreparedAt + 1.0 || !ASC->HasMatchingGameplayTag(FGameplayTag::RequestGameplayTag(TEXT("State.OnGround")))) return false;
					SendTrigger(); Advance(); return false;
				}
				for (TActorIterator<AADEnemyCharacter> It(World); It; ++It)
				{
					if (auto* Controller = Cast<AADEnemyAIController>(It->GetController()))
					{
						Controller->GetCombatStateTreeComponent()->StopLogic(TEXT("Defense PIE fixture"));
						Controller->StopMovement();
					}
					if (auto* Tree = It->FindComponentByClass<UStateTreeComponent>()) Tree->StopLogic(TEXT("Defense PIE fixture"));
					It->GetADAbilitySystemComponent()->CancelAllAbilities(); It->GetCharacterMovement()->StopMovementImmediately();
					Enemy = *It;
				}
				if (!Enemy.IsValid()) { Test->AddError(TEXT("DevelopMap_1 requires an enemy")); return true; }
				FGameplayTagContainer Style; Style.AddTag(FGameplayTag::RequestGameplayTag(TEXT("State.Combat.CommonStyle")));
				ASC->RemoveActiveEffectsWithGrantedTags(Style);
				ASC->ApplyGameplayEffectToSelf(GetDefault<UADGameplayEffect_BurstStyle>(), 1, ASC->MakeEffectContext());
				ASC->SetNumericAttributeBase(UADFeixueAttributeSet::GetHeavyPowerAttribute(), 0);
				// 夹具直接改 GE，跳过了正常切换攻击的完成事件；重选一次再发送玩家输入。
				Player->GetCombatStateTreeComponent()->RestartLogic();
				bPrepared = true; PreparedAt = World->GetTimeSeconds(); return false;
			}
			if (Phase == 1)
			{
				if (Snapshot.CurrentActionTag != Hold) return false;
				Test->TestEqual(TEXT("不足 HeavyPower 进入 Start"), Anim->Montage_GetCurrentSection(), FName(TEXT("Start")));
				Queue->ReleaseInput(Trigger, false);
				Test->TestEqual(TEXT("Start 松手当帧进入 End"), Anim->Montage_GetCurrentSection(), FName(TEXT("End")));
				Advance(); return false;
			}
			if (Phase == 2)
			{
				if (Anim->Montage_GetCurrentSection() == TEXT("Loop")) { Test->AddError(TEXT("提前释放错误进入 Loop")); return true; }
				if (Anim->Montage_GetCurrentSection() != TEXT("End")) return false;
				Test->TestNotEqual(TEXT("Start 松手不播放成功音"), Player->GetCombatAudioComponent()->DebugLastVariantEventId, FName(TEXT("Defense.Parry.Success")));
				Advance(); return false;
			}
			if (Phase == 3)
			{
				if (Snapshot.bHasActiveAction || !bIdle) return false;
				SendTrigger(); Advance(); return false;
			}
			if (Phase == 4)
			{
				if (Snapshot.CurrentActionTag != Hold || Anim->Montage_GetCurrentSection() != TEXT("Loop")) return false;
				Enemy->SetActorLocation(Player->GetActorLocation() + FVector(160,0,0)); Enemy->SetActorRotation(FRotator(0,180,0));
				UClass* GAClass = LoadClass<UADGameplayAbility_AttackBase>(nullptr, TEXT("/Game/ActionDemo/Enemies/CommonMelee/GAS/GA_Enemy_NormalAttack.GA_Enemy_NormalAttack_C"));
				const auto* GA = GAClass->GetDefaultObject<UADGameplayAbility_AttackBase>();
				if (!Enemy->GetCombatComponent()->TryExecuteCombatAbility(GA->AbilityTag)) { Test->AddError(TEXT("Enemy attack activation failed")); return true; }
				const auto* Data = GA->ActionData->AttackPredictionData.Get();
				Enemy->GetMesh()->GetAnimInstance()->Montage_SetPosition(GA->ActionData->AttackMontage, Data->Windows[0].Start - .08f);
				Test->TestTrue(TEXT("PIE 中敌人即将命中"), Player->GetDefenseComponent()->QueryIncomingHits(.15f).bSucceeded);
				Queue->ReleaseInput(Trigger, false);
				Test->TestEqual(TEXT("Loop 松手立即 End"), Anim->Montage_GetCurrentSection(), FName(TEXT("End")));
				Test->TestEqual(TEXT("成功弹刀播放特殊音"), Player->GetCombatAudioComponent()->DebugLastVariantEventId, FName(TEXT("Defense.Parry.Success")));
				Test->TestTrue(TEXT("松手弹刀冻结来袭敌人"), Enemy->GetEnemyHitReactionComponent()->IsActionFrozen());
				Test->TestFalse(TEXT("匹配窗口不能重复奖励"), Player->GetDefenseComponent()->QueryIncomingHits(.15f).bSucceeded);
				Advance(); return false;
			}
			if (Phase == 5)
			{
				if (Snapshot.bHasActiveAction || !bIdle) return false;
				Enemy->GetADAbilitySystemComponent()->CancelAllAbilities();
				ASC->SetNumericAttributeBase(UADFeixueAttributeSet::GetHeavyPowerAttribute(), 3);
				SendTrigger(); Advance(); return false;
			}
			if (Phase == 6)
			{
				if (!Snapshot.bHasActiveAction) return false;
				Test->TestEqual(TEXT("HeavyPower 满时保持 Pro 优先"), Snapshot.CurrentActionTag, Pro);
				Queue->ReleaseInput(Trigger, false);
				return true;
			}
			return false;
		}
	private:
		FAutomationTestBase* Test;
		int32 Phase = 0;
		double Deadline;
		bool bPrepared = false;
		double PreparedAt = 0;
		FString LastDiagnostic;
		TWeakObjectPtr<AADEnemyCharacter> Enemy;
	};
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADDefensePIETest, "ActionDemo.Defense.PIE", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FADDefensePIETest::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/ActionDemo/Maps/DevelopMap_1")));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForEditorNavMeshBuildCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FADStartCombatPIECommand());
	AddCommand(new FDefensePIEScenario(this));
	AddCommand(new FADFinishPIECommand(this));
	return true;
}
#endif
