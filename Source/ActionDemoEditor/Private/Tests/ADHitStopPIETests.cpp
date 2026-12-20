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
#include "AbilitySystem/Attributes/ADBaseAttributeSet.h"
#include "AbilitySystem/Effects/ADGameplayEffect_CombatStyle.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Components/Audio/ADCombatAudioComponent.h"
#include "Components/VFX/ADCombatVFXComponent.h"
#include "Components/Combat/ADCombatTimeComponent.h"
#include "Components/Combat/ADAerialCombatComponent.h"
#include "Components/Combat/ADEnemyHitReactionComponent.h"
#include "Components/StateTreeComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "Core/Tags/ADGameplayTags.h"

namespace
{
	/** 通过真实 Montage、命中窗口和伤害链观察倍率；不在测试中伪造命中事件。 */
	class FHitStopPIEScenario : public IAutomationLatentCommand
	{
	public:
		explicit FHitStopPIEScenario(FAutomationTestBase* InTest) : Test(InTest), Deadline(FPlatformTime::Seconds() + 40.)
		{
			MaxFPS = IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS"));
			OldFPS = MaxFPS->GetFloat();
			TickHandle = FWorldDelegates::OnWorldPostActorTick.AddLambda([this](UWorld* World, ELevelTick, float)
			{
				if (Phase != 2 || World != GEditor->PlayWorld || !Player.IsValid() || !Enemy.IsValid()) return;
				if (!bSourceSlowed && Player->CustomTimeDilation < .99f)
				{
					ADCaptureCombatFrame(*FString::Printf(TEXT("HitFeedback%d.png"), Scenario));
				}
				bSourceSlowed |= Player->CustomTimeDilation < 0.99f;
				bTargetSlowed |= Enemy->CustomTimeDilation < 0.99f;
			});
		}
		virtual ~FHitStopPIEScenario()
		{
			FWorldDelegates::OnWorldPostActorTick.Remove(TickHandle);
			MaxFPS->SetWithCurrentPriority(OldFPS);
		}
		virtual bool Update() override
		{
			const double Now = FPlatformTime::Seconds();
			if (Now > Deadline) { Test->AddError(FString::Printf(TEXT("HitStop PIE scenario %d phase %d timeout"), Scenario, Phase)); return true; }
			UWorld* World = GEditor->PlayWorld;
			if (!World) return false;
			if (!Player.IsValid())
			{
				auto* Candidate = Cast<AADPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(World, 0));
				if (!Candidate || !Candidate->IsCharacterDefinitionAssembled() || !Candidate->GetMesh()->GetAnimInstance()) return false;
				Player = Candidate;
				Player->GetCombatStateTreeComponent()->StopLogic(TEXT("HitStop PIE fixture"));
				Origin = Player->GetActorLocation();
				for (TActorIterator<AADEnemyCharacter> It(World); It; ++It)
				{
					if (auto* Controller = Cast<AADEnemyAIController>(It->GetController()))
					{
						Controller->GetCombatStateTreeComponent()->StopLogic(TEXT("HitStop PIE fixture"));
						Controller->StopMovement();
					}
					if (auto* Tree = It->FindComponentByClass<UStateTreeComponent>()) Tree->StopLogic(TEXT("HitStop PIE fixture"));
					It->GetADAbilitySystemComponent()->CancelAllAbilities();
					It->GetCharacterMovement()->DisableMovement();
					It->SetActorLocation(Origin + FVector(5000, 5000, 0));
					Enemy = *It;
				}
				if (!Enemy.IsValid()) { Test->AddError(TEXT("DevelopMap_1 requires an enemy")); return true; }
			}
			auto* ASC = Player->GetADAbilitySystemComponent();
			auto* TargetASC = Enemy->GetADAbilitySystemComponent();
			const bool bAir = Scenario == 3;
			const bool bBurstSkill = Scenario == 8;
			auto* Audio = Player->GetCombatAudioComponent();
			auto* VFX = Player->GetCombatVFXComponent();
			const bool bInvincible = Scenario == 6;
			const bool bWhiff = Scenario == 7;
			if (Phase == 0)
			{
				MaxFPS->SetWithCurrentPriority(Scenario == 4 ? 30.f : Scenario == 5 ? 120.f : 60.f);
				ASC->CancelAllAbilities();
				Player->GetCombatTimeComponent()->ResetTimeState();
				Player->GetAerialCombatComponent()->ResetAerialCombatState();
				Enemy->FindComponentByClass<UADEnemyHitReactionComponent>()->ResetReactionState();
				Enemy->GetCombatTimeComponent()->ResetTimeState();
				TargetASC->RemoveLooseGameplayTag(FGameplayTag::RequestGameplayTag(TEXT("Status.Invincible")));
				if (bInvincible) TargetASC->AddLooseGameplayTag(FGameplayTag::RequestGameplayTag(TEXT("Status.Invincible")));
				TargetASC->SetNumericAttributeBase(UADBaseAttributeSet::GetMaxHealthAttribute(), 100000.f);
				TargetASC->SetNumericAttributeBase(UADBaseAttributeSet::GetHealthAttribute(), 100000.f);
				FGameplayTagContainer Styles; Styles.AddTag(FGameplayTag::RequestGameplayTag(TEXT("State.Combat.CommonStyle"))); Styles.AddTag(FGameplayTag::RequestGameplayTag(TEXT("State.Combat.BurstStyle")));
				ASC->RemoveActiveEffectsWithGrantedTags(Styles);
				const UGameplayEffect* Style = bAir || bBurstSkill ? static_cast<const UGameplayEffect*>(GetDefault<UADGameplayEffect_BurstStyle>()) : GetDefault<UADGameplayEffect_CommonStyle>();
				ASC->ApplyGameplayEffectToSelf(Style, 1.f, ASC->MakeEffectContext());
				ASC->SetNumericAttributeBase(UADFeixueAttributeSet::GetMindAttribute(), 300.f);
				Player->SetActorLocation(Origin + FVector(0, 0, bAir ? 200 : 0));
				Player->SetActorRotation(FRotator::ZeroRotator);
				Player->GetCharacterMovement()->StopMovementImmediately();
				Player->GetCharacterMovement()->SetMovementMode(bAir ? MOVE_Flying : MOVE_Walking);
				if (bAir) Player->GetAerialCombatComponent()->OpenAirborneOpportunity();
				Enemy->SetActorLocation(Player->GetActorLocation() + FVector(bWhiff ? 5000 : 150, 0, 0));
				Enemy->GetCharacterMovement()->DisableMovement();
				bSourceSlowed = bTargetSlowed = false;
				PreviousAudio = Audio->DebugHitImpactCount;
				PreviousVFX = VFX->DebugHitEventCount;
				ReadyAt = Now + 0.3; Phase = 1;
				return false;
			}
			if (Phase == 1)
			{
				if (Now < ReadyAt) return false;
				const FGameplayTag Action = Scenario == 1 ? FGameplayTag::RequestGameplayTag(TEXT("Ability.CommonAttack.3"))
					: Scenario == 2 ? FGameplayTag::RequestGameplayTag(TEXT("Ability.CommonAttack.4"))
					: bBurstSkill ? ADGameplayTags::Ability_BurstSkill_1
					: bAir ? FGameplayTag::RequestGameplayTag(TEXT("Ability.BurstAirAttack.1")) : FGameplayTag::RequestGameplayTag(TEXT("Ability.CommonAttack.1"));
				if (!Player->GetCombatComponent()->TryExecuteCombatAbility(Action))
				{
					Test->AddError(FString::Printf(TEXT("HitStop scenario %d activation failed: %s"), Scenario, *Action.ToString())); return true;
				}
				Phase = 2; Deadline = Now + 12.;
				return false;
			}
			if (Phase == 2)
			{
				if (Player->GetCombatComponent()->HasActiveAction()) return false;
				ReadyAt = Now + 0.3; Phase = 3;
				return false;
			}
			if (Now < ReadyAt) return false;
			const FString Label = FString::Printf(TEXT("HitStop PIE sample %d"), Scenario);
			Test->TestEqual(Label + TEXT(" source contact feedback"), bSourceSlowed, !bWhiff);
			Test->TestEqual(Label + TEXT(" target contact feedback"), bTargetSlowed, !bWhiff);
			Test->TestEqual(Label + TEXT(" source restored"), Player->CustomTimeDilation, 1.f);
			Test->TestEqual(Label + TEXT(" target restored"), Enemy->CustomTimeDilation, 1.f);
			const float Health = TargetASC->GetNumericAttribute(UADBaseAttributeSet::GetHealthAttribute());
			Test->TestEqual(Label + TEXT(" damage gate"), Health < 100000.f, !bWhiff && !bInvincible);
			const int32 Sounds = Audio->DebugHitImpactCount - PreviousAudio;
			const int32 Effects = VFX->DebugHitEventCount - PreviousVFX;
			Test->TestEqual(Label + TEXT(" 命中音频事件"), Sounds > 0, !bWhiff);
			Test->TestEqual(Label + TEXT(" 命中特效事件与音频次数匹配"), Effects, Sounds);
			if (!bWhiff)
			{
				using EStrength = EADCombatImpactStrength;
				const EStrength Expected = bBurstSkill ? EStrength::Burst
					: Scenario == 2 || bAir ? EStrength::Heavy : Scenario == 1 ? EStrength::Medium : EStrength::Light;
				Test->TestEqual(Label + TEXT(" 音频强度"), Audio->DebugLastImpactEventId,
					UADCombatAudioComponent::ResolveImpactEventId(Expected));
				Test->TestEqual(Label + TEXT(" 特效强度"), VFX->DebugLastHitEventId,
					UADCombatVFXComponent::ResolveHitEventId(Expected));
				// 按首次出现的 Light、Medium、Heavy、Burst 比对实际生成的组件，避免只核对事件名。
				const FVector Scale = VFX->DebugLastHitTransform.GetScale3D();
				if (Scenario <= 2 || bBurstSkill)
				{
					Test->TestTrue(Label + TEXT(" 命中特效应随强度逐档放大"), Scale.GetMin() > PreviousTierScale);
					PreviousTierScale = Scale.GetMax();
				}
				Test->AddInfo(FString::Printf(TEXT("%s %s %s count=%d scale=%.3f"), *Label,
					*Audio->DebugLastImpactEventId.ToString(), *VFX->DebugLastHitEventId.ToString(), Effects,
					Scale.X));
			}
			if (++Scenario == 9) return true;
			Phase = 0; Deadline = Now + 15.;
			return false;
		}
	private:
		FAutomationTestBase* Test;
		TWeakObjectPtr<AADPlayerCharacter> Player;
		TWeakObjectPtr<AADEnemyCharacter> Enemy;
		FVector Origin;
		FDelegateHandle TickHandle;
		IConsoleVariable* MaxFPS;
		float OldFPS;
		double Deadline;
		double ReadyAt = 0.;
		double PreviousTierScale = 0.;
		int32 PreviousAudio = 0;
		int32 PreviousVFX = 0;
		int32 Scenario = 0;
		int32 Phase = 0;
		bool bSourceSlowed = false;
		bool bTargetSlowed = false;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADHitStopPIETest, "ActionDemo.Time.PIE.Samples", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FADHitStopPIETest::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/ActionDemo/Maps/DevelopMap_1")));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForEditorNavMeshBuildCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FADStartCombatPIECommand());
	AddCommand(new FHitStopPIEScenario(this));
	AddCommand(new FADFinishPIECommand(this));
	return true;
}
#endif
