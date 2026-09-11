#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Tests/AutomationEditorCommon.h"
#include "Editor.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Character/Player/ADPlayerCharacter.h"
#include "Character/Enemy/ADEnemyCharacter.h"
#include "Character/Enemy/ADEnemyConfigData.h"
#include "AI/ADEnemyAIController.h"
#include "AbilitySystem/ADAbilitySystemComponent.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_AttackBase.h"
#include "AbilitySystem/Attributes/ADBaseAttributeSet.h"
#include "AbilitySystem/Effects/ADGameplayEffect_Damage.h"
#include "AbilitySystem/Data/ADCombatActionData.h"
#include "Components/Combat/ADAttackPredictionData.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Components/Combat/ADCombatTimeComponent.h"
#include "Components/Combat/ADDefenseComponent.h"
#include "Components/Combat/ADEnemyCombatBehaviorComponent.h"
#include "Components/Combat/ADEnemyHitReactionComponent.h"
#include "Components/StateTreeComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "Core/Tags/ADGameplayTags.h"

namespace
{
class FElitePIEScenario : public IAutomationLatentCommand
{
public:
	FElitePIEScenario(FAutomationTestBase* InTest, bool bInEndurance, bool bInDefenseMatrix = false)
		: Test(InTest), bEndurance(bInEndurance), bDefenseMatrix(bInDefenseMatrix)
	{
		Deadline = FPlatformTime::Seconds() + 60.; MaxFPS = IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS")); OldFPS = MaxFPS->GetFloat();
	}
	~FElitePIEScenario() override { MaxFPS->Set(OldFPS, ECVF_SetByCode); }
	bool Update() override
	{
		const double Now = FPlatformTime::Seconds();
		if (Now > Deadline) { Test->AddError(FString::Printf(TEXT("Elite PIE timeout scenario=%d phase=%d"), Scenario, Phase)); return true; }
		UWorld* World = GEditor->PlayWorld; if (!World) return false;
		if (!Enemy.IsValid())
		{
			auto* Player = Cast<AADPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(World,0));
			if (!Player || !Player->IsCharacterDefinitionAssembled()) return false;
			Hero = Player; Origin = Player->GetActorLocation();
			Player->GetCombatStateTreeComponent()->StopLogic(TEXT("Elite PIE fixture"));
			Player->GetADAbilitySystemComponent()->CancelAllAbilities();
			Player->GetADAbilitySystemComponent()->AddLooseGameplayTag(FGameplayTag::RequestGameplayTag(TEXT("Status.Invincible")));
			TArray<AADEnemyCharacter*> OldEnemies; for (TActorIterator<AADEnemyCharacter> It(World); It; ++It) OldEnemies.Add(*It);
			for (auto* Old : OldEnemies) Old->Destroy();
			auto* Class = LoadClass<AADEnemyCharacter>(nullptr, TEXT("/Game/ActionDemo/Enemies/EliteSwordsman/Blueprints/BP_EliteSwordsman.BP_EliteSwordsman_C"));
			if (!Class) { Test->AddError(TEXT("Elite Blueprint missing")); return true; }
			for (const FString Name : {TEXT("Probe"), TEXT("Combo2"), TEXT("Combo3"), TEXT("Heavy"), TEXT("Dash")})
			{
				const FString Path = TEXT("/Game/ActionDemo/Enemies/EliteSwordsman/GAS/DA_Elite_") + Name;
				const auto* Action = LoadObject<UADCombatActionData>(nullptr, *Path);
				if (!Action || !Action->AttackPredictionData || !Action->AttackPredictionData->IsCurrent())
				{
					Test->AddError(TEXT("Elite prediction must remain current after loading: ") + Path);
					return true;
				}
			}
			FActorSpawnParameters Spawn; Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
			Enemy = World->SpawnActor<AADEnemyCharacter>(Class, Origin + FVector(220,0,0), FRotator(0,180,0), Spawn);
			if (!Enemy.IsValid()) { Test->AddError(TEXT("Elite spawn failed")); return true; }
			auto* Controller = Cast<AADEnemyAIController>(Enemy->GetController());
			if (!Controller) { Test->AddError(TEXT("Elite AIController missing")); return true; }
			Controller->SetCombatTarget(Player);
			if (!bEndurance) { Controller->GetCombatStateTreeComponent()->StopLogic(TEXT("Elite montage fixture")); Enemy->GetADAbilitySystemComponent()->CancelAllAbilities(); }
			ReadyAt = Now + .7; Deadline = Now + (bEndurance ? 220. : 200.); StartedAt = Now;
			return false;
		}
		if (Now < ReadyAt) return false;
		auto* Combat = Enemy->GetCombatComponent(); auto* Reaction = Enemy->GetEnemyHitReactionComponent();
		auto* Anim = Enemy->GetMesh()->GetAnimInstance();
		if (!Anim || !Enemy->GetEnemyConfig() || Enemy->GetEnemyConfig()->Attacks.Num() != 5) { Test->AddError(TEXT("Elite assembly incomplete")); return true; }
		if (bEndurance)
		{
			const auto Snapshot = Combat->GetCombatSnapshot();
			if (Snapshot.bHasActiveAction && Snapshot.CurrentActionSerial != LastSerial)
			{
				LastSerial = Snapshot.CurrentActionSerial; ++StartedActions; Actions.Add(Snapshot.CurrentActionTag); LastActionAt = Now;
			}
			if (LastActionAt == 0) LastActionAt = Now;
			if (Now - LastActionAt > 25.) { Test->AddError(TEXT("Elite AI failed to start another attack for 25 seconds")); return true; }
			const int32 Segment = FMath::Min(2, int32((Now - StartedAt) / 60.));
			MaxFPS->Set(Segment == 0 ? 30.f : Segment == 1 ? 60.f : 120.f, ECVF_SetByCode);
			if (Now - StartedAt < 180.) return false;
			Test->TestTrue(TEXT("三分钟持续启动攻击"), StartedActions >= 10);
			Test->TestTrue(TEXT("自主选招包含不同招式"), Actions.Num() >= 2);
			Test->TestFalse(TEXT("没有永久冻结"), Reaction->IsActionFrozen());
			return true;
		}
		if (bDefenseMatrix) return UpdateDefenseMatrix(Now);
		const auto& Attack = Enemy->GetEnemyConfig()->Attacks[Scenario % 5];
		const bool bArmored = Scenario % 5 >= 3;
		if (Phase == 0)
		{
			MaxFPS->Set(Scenario / 5 == 0 ? 30.f : Scenario / 5 == 1 ? 60.f : 120.f, ECVF_SetByCode);
			Enemy->SetActorLocation(Origin + FVector(220,0,0)); Enemy->SetActorRotation(FRotator(0,180,0));
			Enemy->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
			if (!Combat->TryExecuteCombatAbility(Attack.ActionTag)) { Test->AddError(FString::Printf(TEXT("Elite attack failed: %s"), *Attack.ActionTag.ToString())); return true; }
			Serial = Combat->GetCombatSnapshot().CurrentActionSerial; Phase = 1; ReadyAt = Now + .08; return false;
		}
		if (Phase == 1)
		{
			Test->TestTrue(TEXT("实际攻击 Montage 已启动"), Anim->GetCurrentActiveMontage() != nullptr);
			Test->TestEqual(TEXT("起手霸体与招式配置对应"), Reaction->HasAttackArmor(), bArmored);
			Reaction->FreezeCurrentAction(.6f); FrozenPosition = Anim->Montage_GetPosition(Anim->GetCurrentActiveMontage());
			FrozenClock = Enemy->GetCombatBehaviorComponent()->GetBehaviorTime(); Phase = 2; ReadyAt = Now + .2; return false;
		}
		if (Phase == 2)
		{
			Test->TestTrue(TEXT("冻结中 Montage 不推进"), FMath::IsNearlyEqual(Anim->Montage_GetPosition(Anim->GetCurrentActiveMontage()), FrozenPosition, .001f));
			Test->TestEqual(TEXT("冻结保留原 Action Serial"), Combat->GetCombatSnapshot().CurrentActionSerial, Serial);
			Test->TestEqual(TEXT("冻结暂停战术时钟"), Enemy->GetCombatBehaviorComponent()->GetBehaviorTime(), FrozenClock);
			if (bArmored)
			{
				// 从正式命中入口经过 ReceiveHit/GAS 扣血，不能伪造已结算结果证明霸体承伤。
				FADCombatHitEventData Hit;
				Hit.InstigatorCharacter = Hero.Get(); Hit.TargetCharacter = Enemy.Get();
				Hit.SourceActionTag = FGameplayTag::RequestGameplayTag(TEXT("Ability.CommonAttack.1")); Hit.SourceActionSerial = 1;
				Hit.HitEventTag = FGameplayTag::RequestGameplayTag(TEXT("Event.Hit.Confirm"));
				Hit.DamageEffectClass = UADGameplayEffect_Damage::StaticClass(); Hit.DamageScale = .01f;
				Hit.TargetReaction.bLaunchTarget = true;
				const float Health = Enemy->GetADAbilitySystemComponent()->GetNumericAttribute(UADBaseAttributeSet::GetHealthAttribute());
				const auto Feedback = Reaction->GetArmorFeedbackSnapshot();
				const int32 GroundHits = Reaction->GetReactionSnapshot().GroundHitCount;
				Hero->GetCombatComponent()->HandleHitConfirmed(Hit);
				Hero->GetCombatComponent()->HandleHitConfirmed(Hit);
				Test->TestTrue(TEXT("霸体内正式伤害入口正常扣血"), Enemy->GetADAbilitySystemComponent()->GetNumericAttribute(UADBaseAttributeSet::GetHealthAttribute()) < Health);
				Test->TestEqual(TEXT("连续命中只重启最新反馈"), Reaction->GetArmorFeedbackSnapshot().FeedbackSerial, Feedback.FeedbackSerial + 2);
				Test->TestEqual(TEXT("霸体命中不累计倒地次数"), Reaction->GetReactionSnapshot().GroundHitCount, GroundHits);
				Test->TestFalse(TEXT("霸体拒绝挑飞和常规反应"), Reaction->GetReactionSnapshot().IsActive());
				Test->TestTrue(TEXT("冻结承伤保留霸体"), Reaction->HasAttackArmor());
				Test->TestEqual(TEXT("冻结只记录最新局部反馈"), Reaction->GetArmorHitTime(), 0.f);
			}
			Phase = 3; ReadyAt = Now + .5; return false;
		}
		if (Phase == 3)
		{
			Test->TestFalse(TEXT("冻结正常到期"), Reaction->IsActionFrozen());
			Test->TestEqual(TEXT("续招沿用原 Serial"), Combat->GetCombatSnapshot().CurrentActionSerial, Serial);
			Test->TestTrue(TEXT("解冻继续 Montage"), Anim->Montage_GetPosition(Anim->GetCurrentActiveMontage()) > FrozenPosition);
			SlowPosition = Anim->Montage_GetPosition(Anim->GetCurrentActiveMontage());
			Enemy->GetCombatTimeComponent()->RequestTimedSlow(.2f,.35f); Phase = 40; ReadyAt = Now + .15; return false;
		}
		if (Phase == 40)
		{
			const float Advance = Anim->Montage_GetPosition(Anim->GetCurrentActiveMontage()) - SlowPosition;
			Test->TestEqual(TEXT("慢放期间为 0.2 倍"), Enemy->CustomTimeDilation, .2f);
			Test->TestTrue(TEXT("真实 RHI 慢放时 Montage 持续推进"), Advance > 0.f && Advance < .1f);
			Phase = 4; ReadyAt = Now + .3; return false;
		}
		if (Phase == 4)
		{
			Test->TestEqual(TEXT("局部慢放独立到期"), Enemy->CustomTimeDilation, 1.f);
			Phase = 5; return false;
		}
		if (Phase == 5)
		{
			if (Combat->HasActiveAction()) return false;
			Test->TestFalse(TEXT("完整后摇结束清理霸体"), Reaction->HasAttackArmor());
			if (++Scenario < 15) { Phase = 0; ReadyAt = Now + .3; return false; }
			// 同一 Montage 重启也必须隔离旧 Begin/End 和动作清理。
			if (!Combat->TryExecuteCombatAbility(Attack.ActionTag)) { Test->AddError(TEXT("旧通知测试无法启动攻击")); return true; }
			auto* Montage = Anim->GetCurrentActiveMontage();
			const auto* OldInstance = Anim->GetActiveInstanceForMontage(Montage);
			if (!OldInstance) { Test->AddError(TEXT("旧通知测试缺少 Montage Instance")); return true; }
			const int32 OldInstanceId = OldInstance->GetInstanceID();
			const int32 OldSerial = Combat->GetCombatSnapshot().CurrentActionSerial;
			Reaction->BeginArmorWindow(Montage, -100, OldInstanceId);
			Enemy->GetADAbilitySystemComponent()->CancelAllAbilities();
			Test->TestFalse(TEXT("取消攻击清理霸体"), Reaction->HasAttackArmor());
			if (!Combat->TryExecuteCombatAbility(Attack.ActionTag)) { Test->AddError(TEXT("旧通知测试无法重启攻击")); return true; }
			const auto* NewInstance = Anim->GetActiveInstanceForMontage(Montage);
			if (!NewInstance) { Test->AddError(TEXT("新动作缺少 Montage Instance")); return true; }
			Reaction->BeginArmorWindow(Montage, -100, OldInstanceId);
			Test->TestFalse(TEXT("旧 Montage Instance 的迟到 Begin 被拒绝"), Reaction->HasAttackArmor());
			Reaction->BeginArmorWindow(Montage, -101, NewInstance->GetInstanceID());
			Test->TestTrue(TEXT("新 Montage Instance 可以开启霸体"), Reaction->HasAttackArmor());
			Reaction->EndArmorWindow(Montage, -100);
			Reaction->ClearArmorForAction(OldSerial);
			Test->TestTrue(TEXT("旧 End 和旧动作清理不能移除新霸体"), Reaction->HasAttackArmor());
			Reaction->EndArmorWindow(Montage, -101);
			Test->TestFalse(TEXT("自身 End 正常关闭霸体"), Reaction->HasAttackArmor());
			Enemy->GetADAbilitySystemComponent()->CancelAllAbilities();
			// 冻结中解除占有不能恢复旧动作/路径，也不能永久禁用移动。
			Combat->TryExecuteCombatAbility(Attack.ActionTag); Reaction->FreezeCurrentAction(.6f);
			auto* Controller = Enemy->GetController(); Controller->UnPossess();
			Test->TestFalse(TEXT("UnPossess 清理冻结"), Reaction->IsActionFrozen());
			Test->TestFalse(TEXT("UnPossess 清理动作"), Combat->HasActiveAction());
			Test->TestFalse(TEXT("UnPossess 清理霸体"), Reaction->HasAttackArmor());
			Controller->Possess(Enemy.Get());
			Test->TestNotEqual(TEXT("重新占有没有遗留 MOVE_None"), Enemy->GetCharacterMovement()->MovementMode.GetValue(), MOVE_None);
			Reaction->FreezeCurrentAction(.6f); Enemy->HandleDeath();
			Test->TestFalse(TEXT("死亡清理冻结"), Reaction->IsActionFrozen()); Test->TestFalse(TEXT("死亡清理霸体"), Reaction->HasAttackArmor());
			return true;
		}
		return false;
	}
private:
	bool UpdateDefenseMatrix(double Now)
	{
		auto* Combat = Enemy->GetCombatComponent();
		auto* Anim = Enemy->GetMesh()->GetAnimInstance();
		auto* Defense = Hero->GetDefenseComponent();
		auto* Reaction = Enemy->GetEnemyHitReactionComponent();
		const bool bDodge = Scenario % 2 != 0;
		if (Phase == 0)
		{
			MaxFPS->Set(Scenario / 10 == 0 ? 30.f : Scenario / 10 == 1 ? 60.f : 120.f, ECVF_SetByCode);
			Enemy->SetActorLocation(Origin + FVector(220,0,0)); Enemy->SetActorRotation(FRotator(0,180,0));
			Hero->SetActorLocation(Origin); Defense->ResetDefense();
			if (!Combat->TryExecuteCombatAbility(Enemy->GetEnemyConfig()->Attacks[(Scenario / 2) % 5].ActionTag))
			{ Test->AddError(TEXT("防御矩阵无法启动强敌攻击")); return true; }
			Serial = Combat->GetCombatSnapshot().CurrentActionSerial;
			Phase = 1; ReadyAt = Now + .04; return false;
		}
		if (Phase == 1)
		{
			auto* Montage = Anim->GetCurrentActiveMontage();
			const FString Name = GetNameSafe(Montage);
			const auto Class = Combat->GetCombatSnapshot().CurrentActionAbilityClass;
			const auto* Ability = Class ? Cast<UADGameplayAbility_AttackBase>(Class->GetDefaultObject()) : nullptr;
			const auto* Action = Ability ? Ability->ActionData.Get() : nullptr;
			const auto* Data = Action ? Action->AttackPredictionData.Get() : nullptr;
			if (!Data || Data->Windows.IsEmpty()) { Test->AddError(TEXT("防御矩阵缺少预测窗口: ") + Name); return true; }
			Test->TestFalse(TEXT("提前输入不能奖励"), Defense->QueryIncomingHits(.15f).bSucceeded);
			Anim->Montage_SetPosition(Montage, Data->Windows.Last().End + .01f);
			Test->TestFalse(TEXT("末刀结束后迟到输入不能奖励"), Defense->TryResolveDefense(.15f,.6f).bSucceeded);
			Test->TestFalse(TEXT("迟到输入没有冻结来源"), Reaction->IsActionFrozen());
			TSet<UAnimNotifyState*> Identities;
			FVector FirstContact = Origin; float FirstPosition = 0;
			for (const auto& Window : Data->Windows)
			{
				bool bFound = false;
				// 把真实胶囊放到烘焙刀刃的地面接触位置；查询仍走正式 Sweep/视线/窗口身份链。
				for (int32 Index = 0; Index < Window.Samples.Num() && !bFound; Index += 6)
				{
					const auto& Sample = Window.Samples[Index];
					if (Sample.Anchors.IsEmpty() || Window.Profile->Volumes.IsEmpty()) continue;
					const float Position = FMath::Max(Window.Start - .08f, Sample.Time - .05f);
					Anim->Montage_SetPosition(Montage, Position);
					FTransform FutureOwner = Enemy->GetActorTransform();
					const FTransform Root = Montage->ExtractRootMotionFromTrackRange(Position, Sample.Time, FAnimExtractContext());
					const FQuat MeshRotation = Enemy->GetMesh()->GetRelativeRotation().Quaternion();
					FutureOwner.AddToTranslation(FutureOwner.GetRotation().RotateVector(MeshRotation.RotateVector(Root.GetTranslation())));
					FutureOwner.SetRotation((FutureOwner.GetRotation() * MeshRotation * Root.GetRotation() * MeshRotation.Inverse()).GetNormalized());
					const FTransform Shape = Window.Profile->Volumes[0].LocalTransform * Sample.Anchors[0] * Enemy->GetMesh()->GetRelativeTransform() * FutureOwner;
					const FVector Contact(Shape.GetLocation().X, Shape.GetLocation().Y, Origin.Z);
					Hero->SetActorLocation(Contact);
					const auto Result = Defense->QueryIncomingHits(.15f);
					for (const auto& Hit : Result.Hits)
						if (Hit.Window.Notify.Get() == Montage->Notifies[Window.NotifyIndex].NotifyStateClass)
						{
							if (Identities.IsEmpty()) { FirstContact = Contact; FirstPosition = Position; }
							Identities.Add(Hit.Window.Notify.Get()); bFound = true; break;
						}
				}
				if (!bFound) { Test->AddError(FString::Printf(TEXT("%s 窗口 %d 没有可预测的地面刀刃接触"), *Name, Window.NotifyIndex)); return true; }
			}
			Test->TestEqual(TEXT("每刀使用独立窗口身份"), Identities.Num(), Data->Windows.Num());
			Hero->SetActorLocation(FirstContact); Anim->Montage_SetPosition(Montage, FirstPosition);
			if (bDodge)
			{
				const auto Incoming = Defense->QueryIncomingHits(.15f);
				Test->TestTrue(TEXT("正确时机完美闪避登记成功"), Defense->CommitPerfectDodge(Incoming,.2f,.35f).bSucceeded);
				Test->TestEqual(TEXT("完美闪避飞雪慢放"), Hero->CustomTimeDilation,.2f);
				Test->TestEqual(TEXT("完美闪避敌人慢放"), Enemy->CustomTimeDilation,.2f);
				Test->TestFalse(TEXT("完美闪避不冻结"), Reaction->IsActionFrozen());
				Test->TestFalse(TEXT("重放结果不能再次发奖"), Defense->CommitPerfectDodge(Incoming,.2f,.35f).bSucceeded);
			}
			else
			{
				Test->TestTrue(TEXT("正确时机弹刀登记成功"), Defense->TryResolveDefense(.15f,.6f).bSucceeded);
				Test->TestTrue(TEXT("成功弹刀冻结来源"), Reaction->IsActionFrozen());
				Test->TestFalse(TEXT("同窗口不重复奖励"), Defense->TryResolveDefense(.15f,.6f).bSucceeded);
			}
			Hero->SetActorLocation(Origin + FVector(-1000,0,0));
			Phase = 2; ReadyAt = Now + (bDodge ? .45 : .7); return false;
		}
		Test->TestFalse(TEXT("防御奖励没有遗留冻结"), Reaction->IsActionFrozen());
		Test->TestEqual(TEXT("防御奖励到期恢复飞雪时间"), Hero->CustomTimeDilation,1.f);
		Test->TestEqual(TEXT("防御奖励到期恢复敌人时间"), Enemy->CustomTimeDilation,1.f);
		Test->TestEqual(TEXT("防御奖励保留攻击 Serial"), Combat->GetCombatSnapshot().CurrentActionSerial,Serial);
		Enemy->GetADAbilitySystemComponent()->CancelAllAbilities();
		if (++Scenario == 30) return true;
		Phase = 0; ReadyAt = Now + .2; return false;
	}
	FAutomationTestBase* Test; bool bEndurance; bool bDefenseMatrix;
	TWeakObjectPtr<AADEnemyCharacter> Enemy; TWeakObjectPtr<AADPlayerCharacter> Hero;
	FVector Origin; double Deadline=0, ReadyAt=0, StartedAt=0, LastActionAt=0, FrozenClock=0;
	int32 Phase=0, Scenario=0, Serial=0, LastSerial=INDEX_NONE, StartedActions=0;
	float FrozenPosition=0, SlowPosition=0, OldFPS=0; IConsoleVariable* MaxFPS=nullptr; TSet<FGameplayTag> Actions;
};
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADEliteLifecyclePIETest, "ActionDemo.Enemy.Elite.PIE.Lifecycle", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FADEliteLifecyclePIETest::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/ActionDemo/Maps/DevelopMap_1")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false)); AddCommand(new FElitePIEScenario(this, false));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand()); return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADEliteEndurancePIETest, "ActionDemo.Enemy.Elite.PIE.Endurance", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FADEliteEndurancePIETest::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/ActionDemo/Maps/DevelopMap_1")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false)); AddCommand(new FElitePIEScenario(this, true));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand()); return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADEliteDefenseMatrixPIETest, "ActionDemo.Enemy.Elite.PIE.DefenseMatrix", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FADEliteDefenseMatrixPIETest::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/ActionDemo/Maps/DevelopMap_1")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false)); AddCommand(new FElitePIEScenario(this, false, true));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand()); return true;
}
#endif
