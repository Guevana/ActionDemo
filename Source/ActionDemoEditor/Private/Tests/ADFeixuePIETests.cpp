#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Tests/ADCombatPIECommands.h"
#include "AI/ADEnemyAIController.h"
#include "AbilitySystem/ADAbilitySystemComponent.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_AttackBase.h"
#include "AbilitySystem/Data/ADCombatActionData.h"
#include "Components/Combat/ADDefenseComponent.h"
#include "Components/Combat/ADEnemyHitReactionComponent.h"
#include "AbilitySystem/Attributes/ADFeixueAttributeSet.h"
#include "AbilitySystem/Attributes/ADBaseAttributeSet.h"
#include "Animation/Notifies/ADAnimNotifyState_HitDetection.h"
#include "Components/CapsuleComponent.h"
#include "Components/Combat/ADCombatProjectile.h"
#include "Components/Combat/ADHitDetectionComponent.h"
#include "Components/Combat/ADHitDetectionProfile.h"
#include "AbilitySystem/Effects/ADGameplayEffect_CombatStyle.h"
#include "AbilitySystem/Effects/ADGameplayEffect_FeixueMechanics.h"
#include "Animation/Notifies/ADAnimNotifyState_CameraFrame.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/Camera/ADCameraParameterProvider.h"
#include "Core/CameraObjectInterfaceParameterDefinition.h"
#include "Core/CameraRigAsset.h"
#include "Core/CameraParameters.h"
#include "Engine/UserInterfaceSettings.h"
#include "Core/CameraVariableTable.h"
#include "GameFramework/GameplayCameraComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Character/Data/ADCharacterDefinition.h"
#include "Character/Enemy/ADEnemyCharacter.h"
#include "Character/Player/ADPlayerCharacter.h"
#include "Components/Audio/ADCombatAudioComponent.h"
#include "Components/Camera/ADCombatCameraComponent.h"
#include "Components/Camera/ADCombatSequenceComponent.h"
#include "Components/Combat/ADAerialCombatComponent.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Components/Input/ADAbilityQueueComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StateTreeComponent.h"
#include "Components/Target/ADTargetingComponent.h"
#include "Core/Tags/ADGameplayTags.h"
#include "Engine/LocalPlayer.h"
#include "EngineUtils.h"
#include "EnhancedInputSubsystems.h"
#include "Game/ADPlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Input/Data/ADInputConfigData.h"
#include "InputAction.h"
#include "Kismet/GameplayStatics.h"
#include "UI/Widgets/ADCombatHUDWidget.h"

namespace ADFeixuePIE
{
	using namespace ADGameplayTags;

	// 按装配后的 InputConfig 注入 Enhanced Input。只控制场景初态，不替代 StateTree 或模拟通知。
	struct FPlayer
	{
		AADPlayerCharacter* Hero;
		AADPlayerController* PC;
		UADAbilitySystemComponent* ASC;
		UADCombatComponent* Combat;
		UAnimInstance* Anim;
		UADCombatHUDWidget* HUD;
		FVector Origin;
		FAutomationTestBase* Test;

		bool In(FGameplayTag Action) const { return Combat->GetCombatSnapshot().CurrentActionTag == Action; }
		bool Has(FGameplayTag Tag) const { return ASC->HasMatchingGameplayTag(Tag); }
		bool AtWindow() const { return Combat->IsCancelWindowActive(Window_Combo); }
		bool Idle() const
		{
			const auto States = Hero->GetCombatStateTreeComponent()->GetActiveStateNames();
			return !Combat->HasActiveAction() && !States.IsEmpty()
				&& States.Last() == (Has(State_Combat_BurstStyle) ? TEXT("BurstStyleIdle") : TEXT("CommonStyleIdle"));
		}

		AADEnemyCharacter* GetEnemy() const
		{
			TActorIterator<AADEnemyCharacter> It(Hero->GetWorld());
			return It ? *It : nullptr;
		}

		bool PrepareIncoming(AADEnemyCharacter* Enemy = nullptr) const
		{
			if (!Enemy) Enemy = GetEnemy();
			UClass* Class = LoadClass<UADGameplayAbility_AttackBase>(nullptr,
				TEXT("/Game/ActionDemo/Enemies/CommonMelee/GAS/GA_Enemy_NormalAttack.GA_Enemy_NormalAttack_C"));
			if (!Test->TestNotNull(TEXT("敌方角色"), Enemy) || !Test->TestNotNull(TEXT("普通敌人攻击"), Class)) return false;
			const auto* GA = Class->GetDefaultObject<UADGameplayAbility_AttackBase>();
			const auto* Prediction = GA->ActionData ? GA->ActionData->AttackPredictionData.Get() : nullptr;
			if (!Test->TestTrue(TEXT("来袭轨迹可用"), Prediction && !Prediction->Windows.IsEmpty())) return false;
			Enemy->GetCharacterMovement()->StopMovementImmediately();
			Enemy->SetActorLocation(Hero->GetActorLocation() + FVector(145., 0., 0.), false, nullptr, ETeleportType::TeleportPhysics);
			Enemy->SetActorRotation(FRotator(0., 180., 0.));
			const auto Result = Enemy->GetCombatComponent()->TryExecuteCombatAbilityDetailed(GA->AbilityTag);
			if (!Test->TestTrue(*FString::Printf(TEXT("启动来袭动作 %s"), *Result.ToDebugString()), Result.bSucceeded)) return false;
			Enemy->GetMesh()->GetAnimInstance()->Montage_SetPosition(Prediction->Montage, Prediction->Windows[0].Start - .10f);
			return Test->TestTrue(TEXT("玩家即将遭遇有效攻击"), Hero->GetDefenseComponent()->QueryIncomingHits(.15f).bSucceeded);
		}

		void Input(FGameplayTag Tag) const
		{
			auto* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer());
			const auto* Config = Hero->GetCharacterDefinition()->InputConfig.Get();
			const auto* Binding = Config ? Config->AbilityInputBindings.FindByPredicate([Tag](const FADAbilityInputBinding& Entry)
				{ return Entry.InputTag == Tag; }) : nullptr;
			if (!Binding || !Binding->InputAction || !Subsystem)
			{
				Test->AddError(FString::Printf(TEXT("输入装配失败 %s"), *Tag.ToString()));
				return;
			}
			Subsystem->InjectInputForAction(Binding->InputAction, FInputActionValue(true), {}, {});
		}

		void Resource(const FGameplayAttribute& Attribute, float Expected) const
		{
			Test->TestEqual(*Attribute.GetName(), ASC->GetNumericAttribute(Attribute), Expected);
			FADUIAttributeState State;
			if (Test->TestTrue(TEXT("HUD 存在对应属性"), HUD->FindAttributeState(FName(*Attribute.GetName()), State)))
			{
				Test->TestEqual(TEXT("HUD 与 ASC 同步"), State.CurrentValue, Expected);
			}
		}

		bool ReadAttackOffset(FVector& Offset, FVector* DefaultOffset = nullptr) const
		{
			auto* Rig = LoadObject<UCameraRigAsset>(nullptr, TEXT("/Game/ActionDemo/Characters/Feixue/Camera/CR_CommonAttack04"));
			auto* Camera = Hero->GetCameraComponent();
			if (!Rig || !Camera || !Camera->GetEvaluationContext().IsValid()) return false;
			auto* Result = Camera->GetInitialResult().GetResult();
			if (!Result) return false;
			for (const auto& Parameter : Rig->GetParameterDefinitions())
			{
				if (Parameter.ParameterName == TEXT("Attack04Location") && Parameter.VariableType == ECameraVariableType::Vector3d)
				{
					if (DefaultOffset)
					{
						const auto& Bag = Rig->GetDefaultParameters();
						const auto* Type = Bag.GetPropertyBagStruct();
						const auto* Desc = Type ? Type->FindPropertyDescByID(Parameter.ParameterGuid) : nullptr;
						if (!Desc) return false;
						const auto Value = Bag.GetValueStruct<FVector3dCameraParameter>(*Desc);
						if (!Value.HasValue()) return false;
						*DefaultOffset = Value.GetValue()->Value;
					}
					return Result->VariableTable.TryGetValue(Parameter.VariableID, Offset);
				}
			}
			return false;
		}

		void CheckSequence(bool bPlaying, bool bLockedOn = false) const
		{
			Test->TestEqual(TEXT("特写状态"), Hero->GetCombatSequenceComponent()->IsCombatSequenceActive(), bPlaying);
			Test->TestEqual(TEXT("特写的移动锁"), PC->IsMoveInputIgnored(), bPlaying);
			Test->TestEqual(TEXT("特写与锁敌的合并视角锁"), Hero->IsLookInputLocked(), bPlaying || bLockedOn);
			Test->TestEqual(TEXT("特写的 HUD"), HUD->GetVisibility() == ESlateVisibility::Collapsed, bPlaying);
			if (!bPlaying)
			{
				Test->TestEqual(TEXT("恢复角色时间"), Hero->CustomTimeDilation, 1.f);
				Test->TestTrue(TEXT("恢复视角目标"), PC->GetViewTarget() == Hero);
			}
		}
	};

	class FScenario final : public IAutomationLatentCommand
	{
	public:
		FScenario(FAutomationTestBase* InTest, bool bBurst) : Test(InTest), bStartInBurst(bBurst)
		{
			Deadline = FPlatformTime::Seconds() + 45.;
		}

		void Step(const TCHAR* Description, TFunction<bool(const FPlayer&)> Run)
		{
			Steps.Emplace(Description, MoveTemp(Run));
		}

		void Special(FGameplayTag Attack)
		{
			Step(TEXT("爆发普攻窗口按 Shift"), [Attack](const FPlayer& P)
			{
				if (!P.In(Attack) || !P.AtWindow()) return false;
				// IMC_PlayerDefault 的 LeftShift 同时映射这两个动作，Chill 达标应只进入特殊攻击。
				P.Input(Input_Dodge);
				P.Input(Input_StartSpAttack);
				return true;
			});
		}

		void Combo(FGameplayTag Current, FGameplayTag Next, bool bIncoming = false)
		{
			Step(TEXT("窗口内轻攻击"), [this, Current, bIncoming](const FPlayer& P)
			{
				if (!P.In(Current) || !P.AtWindow()) return false;
				P.Test->TestEqual(TEXT("当前窗口只拥有一层"), P.ASC->GetTagCount(Window_Combo), 1);
				if (bIncoming)
				{
					// 二段可能在三段开始前击中来袭者。每段单独使用一个敌人，保留真实的受击与冻结逻辑。
					const auto* Template = P.GetEnemy();
					if (!P.Test->TestNotNull(TEXT("来袭者模板"), Template)) return true;
					ParrySource = P.Hero->GetWorld()->SpawnActor<AADEnemyCharacter>(Template->GetClass(),
						P.Origin + FVector(-1400., 0., 0.), FRotator::ZeroRotator);
					if (!P.Test->TestNotNull(TEXT("独立来袭者"), ParrySource.Get())) return true;
					if (auto* AI = Cast<AADEnemyAIController>(ParrySource->GetController()))
					{
						AI->GetCombatStateTreeComponent()->StopLogic(TEXT("Feixue parry fixture"));
						AI->StopMovement();
					}
					if (!P.PrepareIncoming(ParrySource.Get())) return true;
				}
				P.Input(Input_Attack_Light);
				return true;
			});
			Step(TEXT("连段交接"), [this, Next, bIncoming](const FPlayer& P)
			{
				if (!P.In(Next)) return false;
				P.Test->TestFalse(TEXT("不继承前段窗口"), P.Has(Window_Combo));
				P.Test->TestFalse(TEXT("消费输入"), P.Hero->GetAbilityQueueComponent()->HasBufferedInput());
				if (bIncoming)
				{
					auto* Enemy = ParrySource.Get();
					if (!P.Test->TestNotNull(TEXT("特殊攻击的来袭者"), Enemy)) return true;
					P.Test->TestTrue(*FString::Printf(TEXT("%s 启动时弹刀"), *Next.ToString()),
						Enemy->GetEnemyHitReactionComponent()->IsActionFrozen());
					P.Test->TestFalse(TEXT("来源窗口只抵消一次"), P.Hero->GetDefenseComponent()->QueryIncomingHits(.15f).bSucceeded);
					Enemy->Destroy();
					ParrySource.Reset();
				}
				return true;
			});
		}

		virtual bool Update() override
		{
			if (FPlatformTime::Seconds() > Deadline)
			{
				Test->AddError(FString::Printf(TEXT("玩家步骤 %d %s 超时。%s"), Index,
					Index == INDEX_NONE ? TEXT("装配") : Steps[Index].Key, *Diagnostic));
				return true;
			}
			UWorld* World = GEditor->PlayWorld;
			if (!World) return false;
			auto* Hero = Cast<AADPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(World, 0));
			auto* PC = Cast<AADPlayerController>(UGameplayStatics::GetPlayerController(World, 0));
			if (!Hero || !PC || !Hero->IsCharacterDefinitionAssembled() || !Hero->GetMesh()->GetAnimInstance())
			{
				Diagnostic = FString::Printf(TEXT("Pawn=%s PC=%s Definition=%d Anim=%s"), *GetNameSafe(Hero),
					*GetNameSafe(PC), Hero && Hero->IsCharacterDefinitionAssembled(),
					Hero ? *GetNameSafe(Hero->GetMesh()->GetAnimInstance()) : TEXT("-"));
				return false;
			}
			if (!HUD.IsValid())
			{
				TArray<UUserWidget*> Widgets;
				UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Widgets, UADCombatHUDWidget::StaticClass(), true);
				if (Widgets.Num() != 1) { Diagnostic = FString::Printf(TEXT("HUD 数量 %d"), Widgets.Num()); return false; }
				HUD = CastChecked<UADCombatHUDWidget>(Widgets[0]);
			}
			FPlayer P{Hero, PC, Hero->GetADAbilitySystemComponent(), Hero->GetCombatComponent(),
				Hero->GetMesh()->GetAnimInstance(), HUD.Get(), Origin, Test};
			if (!bPrepared)
			{
				for (TActorIterator<AADEnemyCharacter> It(World); It; ++It)
				{
					if (auto* AI = Cast<AADEnemyAIController>(It->GetController()))
					{
						AI->GetCombatStateTreeComponent()->StopLogic(TEXT("Feixue PIE fixture"));
						AI->StopMovement();
					}
					It->GetADAbilitySystemComponent()->CancelAllAbilities();
					It->SetActorLocation(Hero->GetActorLocation() + FVector(-2000, 0, 0));
				}
				if (bStartInBurst)
				{
					FGameplayTagContainer Common(State_Combat_CommonStyle);
					P.ASC->RemoveActiveEffectsWithGrantedTags(Common);
					P.ASC->ApplyGameplayEffectToSelf(GetDefault<UADGameplayEffect_BurstStyle>(), 1.f, P.ASC->MakeEffectContext());
					Hero->GetCombatStateTreeComponent()->RestartLogic();
				}
				Origin = Hero->GetActorLocation();
				bPrepared = true;
				ReadyAt = World->GetTimeSeconds() + .65;
				return false;
			}

			if (Index == INDEX_NONE)
			{
				if (World->GetTimeSeconds() < ReadyAt || !P.Idle() || !P.Has(State_OnGround)) return false;
				auto* Model = HUD->GetCombatViewModel();
				if (!Test->TestNotNull(TEXT("HUD ViewModel"), Model) || !Test->TestTrue(TEXT("HUD 绑定初始快照"), Model->HasSnapshot())) return true;
				Test->TestTrue(TEXT("初始 HUD 可见"), HUD->IsVisible());
				Test->TestEqual(TEXT("属性槽"), Model->GetAttributeStates().Num(), 4);
				Test->TestEqual(TEXT("技能槽"), Model->GetAbilityStates().Num(), 8);
				for (const auto& State : Model->GetAbilityStates())
				{
					Test->TestTrue(*State.ViewId.ToString(), State.bIsGranted);
				}
				Index = 0;
			}
			if (Steps[Index].Value(P))
			{
				++Index;
				// 收刀可以远长于动作占用期，等待自然结束的步骤须覆盖素材本身的时长。
				const UAnimMontage* Active = P.Anim->GetCurrentActiveMontage();
				Deadline = FPlatformTime::Seconds() + FMath::Max(16.f, Active ? Active->GetPlayLength() + 5.f : 0.f);
			}
			if (Index == Steps.Num()) return true;
			if (Deadline - FPlatformTime::Seconds() < 1.)
			{
				Diagnostic = FString::Printf(TEXT("Action=%s Montage=%s Position=%.2f Tree=%s"),
					*P.Combat->GetCombatSnapshot().CurrentActionTag.ToString(), *GetNameSafe(P.Anim->GetCurrentActiveMontage()),
					P.Anim->Montage_GetPosition(nullptr), *Hero->GetCombatStateTreeComponent()->GetDebugInfoString());
			}
			return false;
		}

	private:
		FAutomationTestBase* Test;
		bool bStartInBurst;
		bool bPrepared = false;
		FVector Origin = FVector::ZeroVector;
		double ReadyAt = 0.;
		double Deadline;
		int32 Index = INDEX_NONE;
		TWeakObjectPtr<UADCombatHUDWidget> HUD;
		TWeakObjectPtr<AADEnemyCharacter> ParrySource;
		FString Diagnostic;
		TArray<TPair<const TCHAR*, TFunction<bool(const FPlayer&)>>> Steps;
	};

	static FScenario* Start(FAutomationTestBase* Test, bool bBurst = false,
		const TCHAR* Map = TEXT("/Game/ActionDemo/Maps/DevelopMap_1"))
	{
		Test->AddCommand(new FEditorLoadMap(Map));
		Test->AddCommand(new FWaitForEditorNavMeshBuildCommand());
		Test->AddCommand(new FADStartCombatPIECommand());
		auto* Scenario = new FScenario(Test, bBurst);
		Test->AddCommand(Scenario);
		Test->AddCommand(new FADFinishPIECommand(Test));
		return Scenario;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADFeixueGroundTest, "ActionDemo.Feixue.PIE.Ground",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FADFeixueGroundTest::RunTest(const FString& Parameters)
{
	using namespace ADGameplayTags;
	using namespace ADFeixuePIE;
	auto* Scenario = Start(this);
	Scenario->Step(TEXT("初始状态"), [](const FPlayer& P)
	{
		ADCaptureCombatFrame(TEXT("FeixueHUD.png"));
		P.Resource(UADFeixueAttributeSet::GetMindAttribute(), 0.f);
		P.Test->TestFalse(TEXT("心念不足不可重击"), P.ASC->QueryAbilityAvailabilityByActionTag(Ability_CommonAttack_4).bMechanicallyAvailable);
		// 使用 StateTree Task 的真实执行入口，拒绝时应返回可定位的原因且不污染动作或输入。
		const auto Missing = P.Combat->TryExecuteCombatAbilityDetailed(Ability_Enemy_CommonAttack_1);
		P.Test->TestTrue(TEXT("未授予的动作"), !Missing.bSucceeded
			&& Missing.FailureReason == EADCombatAbilityFailureReason::AbilityNotGranted);
		const auto Stale = P.Combat->TryExecuteCombatAbilityDetailed(Ability_CommonAttack_1, Input_Attack_Light);
		P.Test->TestTrue(TEXT("缺少匹配缓冲时带有请求输入"), !Stale.bSucceeded
			&& Stale.FailureReason == EADCombatAbilityFailureReason::BufferedInputUnavailable
			&& Stale.ToDebugString().Contains(Input_Attack_Light.GetTag().ToString()));
		const auto Locked = P.Combat->TryExecuteCombatAbilityDetailed(Ability_CommonAttack_4);
		P.Test->TestTrue(TEXT("资源不足返回 GAS 拒绝阶段和原因"), !Locked.bSucceeded && !Locked.Detail.IsEmpty()
			&& (Locked.FailureReason == EADCombatAbilityFailureReason::CanActivateRejected
				|| Locked.FailureReason == EADCombatAbilityFailureReason::CommitCheckRejected));
		P.Test->TestTrue(TEXT("被拒绝后未占用动作"), P.Idle());
		P.Test->TestFalse(TEXT("未解锁不可切换"), P.ASC->QueryAbilityAvailabilityByActionTag(Ability_StyleSwitch_EnterBurst).bMechanicallyAvailable);
		P.Input(Input_Skill);
		return true;
	});
	Scenario->Step(TEXT("普通技能"), [](const FPlayer& P) { return P.In(Ability_CommonSkill); });
	auto CaptureSlash = [Scenario](FGameplayTag Tag, float Time, const TCHAR* Filename)
	{
		if (!FParse::Param(FCommandLine::Get(), TEXT("ADCaptureCombat"))) return;
		Scenario->Step(TEXT("采集普攻刀光"), [Tag, Time, Filename](const FPlayer& P)
		{
			if (!P.In(Tag) || P.Anim->Montage_GetPosition(nullptr) < Time) return false;
			ADCaptureCombatFrame(Filename);
			return true;
		});
	};
	for (int32 Chain = 0; Chain < 2; ++Chain)
	{
		Scenario->Step(TEXT("开始普攻"), [](const FPlayer& P)
		{
			if (!P.Idle()) return false;
			P.Input(Input_Attack_Light);
			return true;
		});
		if (Chain == 1) CaptureSlash(Ability_CommonAttack_1, .28f, TEXT("CommonSlash1.png"));
		Scenario->Step(TEXT("一段窗口前预输入"), [](const FPlayer& P)
		{
			if (!P.In(Ability_CommonAttack_1) || P.Anim->Montage_GetPosition(nullptr) < .415f) return false;
			P.Test->TestFalse(TEXT("预输入早于 Combo 窗口"), P.AtWindow());
			auto* Queue = P.Hero->GetAbilityQueueComponent();
			Queue->BufferInputTag(Input_Attack_Light);
			const auto Rejected = P.Combat->TryExecuteCombatAbilityDetailed(Ability_CommonAttack_2, Input_Attack_Light);
			P.Test->TestTrue(TEXT("直接执行被取消规则拒绝，诊断保留当前动作和窗口原因"),
				!Rejected.bSucceeded && Rejected.FailureReason == EADCombatAbilityFailureReason::CancelRuleRejected
				&& Rejected.CancelFailureReason == EADCancelFailureReason::WindowNotOpen
				&& Rejected.ToDebugString().Contains(Ability_CommonAttack_1.GetTag().ToString()) && P.In(Ability_CommonAttack_1));
			P.Test->TestTrue(TEXT("窗口前拒绝不消费输入"), Queue->HasBufferedInput());
			Queue->ClearBufferedInput();
			P.Input(Input_Attack_Light);
			return true;
		});
		Scenario->Step(TEXT("预输入自动转二段"), [](const FPlayer& P)
		{
			if (!P.In(Ability_CommonAttack_2)) return false;
			P.Test->TestFalse(TEXT("预输入精确消费"), P.Hero->GetAbilityQueueComponent()->HasBufferedInput());
			return true;
		});
		if (Chain == 1) CaptureSlash(Ability_CommonAttack_2, .42f, TEXT("CommonSlash2.png"));
		Scenario->Combo(Ability_CommonAttack_2, Ability_CommonAttack_3);
		if (Chain == 1) CaptureSlash(Ability_CommonAttack_3, .59f, TEXT("CommonSlash3.png"));
		Scenario->Step(TEXT("三段正常结束"), [Chain](const FPlayer& P)
		{
			if (!P.Idle()) return false;
			P.Resource(UADFeixueAttributeSet::GetMindAttribute(), Chain == 0 ? 200.f : 300.f);
			P.Test->TestFalse(TEXT("三段结束无残留窗口"), P.Has(Window_Combo));
			return true;
		});
	}
	Scenario->Step(TEXT("长按触发四段"), [](const FPlayer& P)
	{
		if (P.In(Ability_CommonAttack_4)) return true;
		P.Input(Input_Attack_Trigger);
		return false;
	});
	for (float Time : {.8f, 1.6f, 2.3f, 2.9f})
	{
		Scenario->Step(TEXT("重击动作镜头和参数表"), [Time](const FPlayer& P)
		{
			if (!P.In(Ability_CommonAttack_4) || P.Anim->Montage_GetPosition(nullptr) < Time) return false;
			FVector Offset = FVector::ZeroVector;
			FVector DefaultOffset = FVector::ZeroVector;
			const bool bWritten = P.ReadAttackOffset(Offset, &DefaultOffset);
			P.Test->TestTrue(TEXT("四段重击向 Rig 传入有效位置"), bWritten && !Offset.ContainsNaN());
			if (bWritten)
			{
				P.Test->TestTrue(TEXT("重击窗口内存在动态抬升，退出后恢复 Rig 默认值"),
					Time < 2.6f ? Offset.Z > DefaultOffset.Z : Offset.Equals(DefaultOffset, .1));
				if (Time < 2.6f)
				{
					// 取实际蒙皮网格的包围盒中心，检查抬升和落地时角色没有随镜头移出画面。
					FVector2D Point;
					int32 Width = 0, Height = 0;
					P.PC->GetViewportSize(Width, Height);
					const bool bVisible = P.PC->ProjectWorldLocationToScreen(P.Hero->GetMesh()->Bounds.Origin, Point, true);
					P.Test->TestTrue(TEXT("重击角色位于画面内"), bVisible && Point.X > 0 && Point.X < Width
						&& Point.Y > 0 && Point.Y < Height);
				}
			}
			P.Test->TestEqual(TEXT("视角锁仅在动作窗口内生效"), P.Hero->IsLookInputLocked(), Time < 2.6f);
			P.Test->AddInfo(FString::Printf(TEXT("Attack04 t=%.2f Offset=%s CameraDistance=%.1f"), Time,
				*Offset.ToString(), FVector::Dist(P.PC->PlayerCameraManager->GetCameraLocation(), P.Hero->GetActorLocation())));
			ADCaptureCombatFrame(Time < 1.f ? TEXT("Attack04Start.png") : Time < 2.f ? TEXT("Attack04Mid.png")
				: Time < 2.6f ? TEXT("Attack04Flash.png") : TEXT("Attack04Release.png"));
			return true;
		});
	}
	Scenario->Step(TEXT("四段消耗与解锁"), [](const FPlayer& P)
	{
		if (!P.Idle()) return false;
		P.Resource(UADFeixueAttributeSet::GetMindAttribute(), 0.f);
		P.Test->TestTrue(TEXT("四段正常完成解锁"), P.ASC->QueryAbilityAvailabilityByActionTag(Ability_StyleSwitch_EnterBurst).bMechanicallyAvailable);
		P.Input(Input_Liberation);
		return true;
	});
	Scenario->Step(TEXT("打断第一次特写"), [](const FPlayer& P)
	{
		if (!P.In(Ability_StyleSwitch_EnterBurst) || P.Anim->Montage_GetPosition(nullptr) < .35f) return false;
		P.CheckSequence(true);
		P.ASC->CancelAllAbilities();
		return true;
	});
	Scenario->Step(TEXT("打断保留解锁"), [](const FPlayer& P)
	{
		if (!P.Idle()) return false;
		P.CheckSequence(false);
		P.Test->TestTrue(TEXT("中断保留普通形态"), P.Has(State_Combat_CommonStyle) && !P.Has(State_Combat_BurstStyle));
		P.Test->TestTrue(TEXT("中断可再次释放"), P.ASC->QueryAbilityAvailabilityByActionTag(Ability_StyleSwitch_EnterBurst).bMechanicallyAvailable);
		P.Input(Input_Liberation);
		return true;
	});
	Scenario->Step(TEXT("第一次大招尾帧"), [](const FPlayer& P)
	{
		if (!P.In(Ability_StyleSwitch_EnterBurst) || P.Anim->Montage_GetPosition(nullptr) < 4.7f) return false;
		P.CheckSequence(true);
		ADCaptureCombatFrame(TEXT("CommonCinematicTail.png"));
		P.Test->TestTrue(TEXT("特写期间保持原形态"), P.Has(State_Combat_CommonStyle));
		return true;
	});
	Scenario->Step(TEXT("完成进入爆发"), [](const FPlayer& P)
	{
		if (!P.Idle() || !P.Has(State_Combat_BurstStyle)) return false;
		P.CheckSequence(false);
		P.Test->TestFalse(TEXT("形态互斥"), P.Has(State_Combat_CommonStyle));
		// 两次切换攻击分别在 Commit 时结算，中断不退款。
		P.Resource(UADFeixueAttributeSet::GetChillAttribute(), 100.f);
		ADCaptureCombatFrame(TEXT("BurstHUD.png"));
		P.Resource(UADFeixueAttributeSet::GetPreHeavyPowerAttribute(), 3.f);
		P.Test->TestTrue(TEXT("已收到 Montage 音频通知"), P.Hero->GetCombatAudioComponent()->DebugNotifyEventCount > 0);
		// 多轮无人目标的根运动会跨越场地边界，每个独立地面场景在初始落脚点起步。
		P.Hero->SetActorLocation(P.Origin, false, nullptr, ETeleportType::TeleportPhysics);
		P.Hero->SetActorRotation(FRotator::ZeroRotator);
		return true;
	});
	Scenario->Step(TEXT("爆发起手"), [](const FPlayer& P)
	{
		if (!P.Has(State_OnGround)) return false;
		P.Input(Input_Attack_Light);
		return true;
	});
	Scenario->Combo(Ability_BurstAttack_1, Ability_BurstAttack_2);
	Scenario->Combo(Ability_BurstAttack_2, Ability_BurstAttack_3);
	Scenario->Combo(Ability_BurstAttack_3, Ability_BurstAttack_4);
	Scenario->Combo(Ability_BurstAttack_4, Ability_BurstAttack_5);
	Scenario->Step(TEXT("五段结束"), [](const FPlayer& P)
	{
		if (!P.Idle()) return false;
		P.Test->TestFalse(TEXT("不足三点不能退出"), P.ASC->QueryAbilityAvailabilityByActionTag(Ability_StyleSwitch_EnterCommon).bMechanicallyAvailable);
		P.Test->AddInfo(FString::Printf(TEXT("爆发五段后落点 %s OnGround=%d"), *P.Hero->GetActorLocation().ToString(), P.Has(State_OnGround)));
		P.Hero->SetActorLocation(P.Origin, false, nullptr, ETeleportType::TeleportPhysics);
		P.Hero->SetActorRotation(FRotator::ZeroRotator);
		P.ASC->SetNumericAttributeBase(UADFeixueAttributeSet::GetChillAttribute(), 300.f);
		return true;
	});
	Scenario->Step(TEXT("地面特殊攻击起手"), [](const FPlayer& P)
	{
		if (!P.Has(State_OnGround)) return false;
		P.Input(Input_Attack_Light);
		return true;
	});
	Scenario->Special(Ability_BurstAttack_1);
	Scenario->Step(TEXT("架势不消耗"), [](const FPlayer& P)
	{
		if (!P.In(Ability_BurstSpAttack_1)) return false;
		P.Resource(UADFeixueAttributeSet::GetChillAttribute(), 300.f);
		return true;
	});
	Scenario->Combo(Ability_BurstSpAttack_1, Ability_BurstSpAttack_2, /*bIncoming=*/true);
	Scenario->Combo(Ability_BurstSpAttack_2, Ability_BurstSpAttack_3, /*bIncoming=*/true);
	Scenario->Step(TEXT("地面特殊连段结算"), [](const FPlayer& P)
	{
		if (!P.Idle()) return false;
		P.Resource(UADFeixueAttributeSet::GetChillAttribute(), 100.f);
		P.Resource(UADFeixueAttributeSet::GetPreHeavyPowerAttribute(), 1.f);
		P.Resource(UADFeixueAttributeSet::GetHeavyPowerAttribute(), 2.f);
		P.Hero->SetActorLocation(P.Origin, false, nullptr, ETeleportType::TeleportPhysics);
		P.Hero->SetActorRotation(FRotator::ZeroRotator);
		return true;
	});
	Scenario->Step(TEXT("地面最后一轮"), [](const FPlayer& P)
	{
		if (!P.Has(State_OnGround)) return false;
		P.Input(Input_Attack_Light);
		return true;
	});
	Scenario->Special(Ability_BurstAttack_1);
	Scenario->Combo(Ability_BurstSpAttack_1, Ability_BurstSpAttack_2);
	Scenario->Step(TEXT("第二次大招条件"), [](const FPlayer& P)
	{
		if (!P.Idle()) return false;
		P.Resource(UADFeixueAttributeSet::GetHeavyPowerAttribute(), 3.f);
		P.Resource(UADFeixueAttributeSet::GetChillAttribute(), 0.f);
		P.Input(Input_Liberation);
		return true;
	});
	Scenario->Step(TEXT("第二次大招尾帧"), [](const FPlayer& P)
	{
		if (!P.In(Ability_StyleSwitch_EnterCommon) || P.Anim->Montage_GetPosition(nullptr) < 5.32f) return false;
		P.CheckSequence(true);
		P.Resource(UADFeixueAttributeSet::GetHeavyPowerAttribute(), 0.f);
		return true;
	});
	Scenario->Step(TEXT("返回普通形态"), [](const FPlayer& P)
	{
		if (!P.Idle() || !P.Has(State_Combat_CommonStyle)) return false;
		P.CheckSequence(false);
		P.Test->TestFalse(TEXT("解锁已消费"), P.ASC->QueryAbilityAvailabilityByActionTag(Ability_StyleSwitch_EnterBurst).bMechanicallyAvailable);
		P.Test->TestFalse(TEXT("形态唯一"), P.Has(State_Combat_BurstStyle));
		return true;
	});
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADFeixueAerialTest, "ActionDemo.Feixue.PIE.Aerial",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FADFeixueAerialTest::RunTest(const FString& Parameters)
{
	using namespace ADGameplayTags;
	using namespace ADFeixuePIE;
	auto* Scenario = Start(this, true);
	Scenario->Step(TEXT("地面升空"), [](const FPlayer& P)
	{
		P.Input(Input_Skill);
		return true;
	});
	Scenario->Combo(Ability_BurstSkill_1, Ability_BurstAirAttack_1);
	Scenario->Combo(Ability_BurstAirAttack_1, Ability_BurstAirAttack_2);
	Scenario->Combo(Ability_BurstAirAttack_2, Ability_BurstAirAttack_3);
	Scenario->Step(TEXT("第一轮落地"), [](const FPlayer& P)
	{
		if (!P.Idle() || !P.Has(State_OnGround)) return false;
		P.Test->TestFalse(TEXT("落地回收空战周期"), P.Hero->GetAerialCombatComponent()->IsAerialCombatActive());
		P.Resource(UADFeixueAttributeSet::GetChillAttribute(), 100.f);
		P.Input(Input_Jump);
		return true;
	});
	Scenario->Step(TEXT("跳跃后空中技能"), [](const FPlayer& P)
	{
		if (!P.Has(State_InAir) || !P.Hero->GetAerialCombatComponent()->CanStartAerialCombo()) return false;
		P.Input(Input_Skill);
		return true;
	});
	Scenario->Step(TEXT("空中技能启动"), [](const FPlayer& P) { return P.In(Ability_BurstSkill_2); });
	Scenario->Step(TEXT("空中技能落地重置"), [](const FPlayer& P)
	{
		if (!P.Idle() || !P.Has(State_OnGround)) return false;
		P.Resource(UADFeixueAttributeSet::GetChillAttribute(), 200.f);
		P.ASC->SetNumericAttributeBase(UADFeixueAttributeSet::GetPreHeavyPowerAttribute(), 3.f);
		P.Input(Input_Jump);
		return true;
	});
	Scenario->Step(TEXT("跳跃接空攻后转特殊攻击"), [](const FPlayer& P)
	{
		if (!P.Has(State_InAir) || !P.Hero->GetAerialCombatComponent()->CanStartAerialCombo()) return false;
		P.Input(Input_Attack_Light);
		return true;
	});
	Scenario->Special(Ability_BurstAirAttack_1);
	Scenario->Combo(Ability_BurstAirSpAttack_1, Ability_BurstAirSpAttack_2, /*bIncoming=*/true);
	Scenario->Combo(Ability_BurstAirSpAttack_2, Ability_BurstAirSpAttack_3, /*bIncoming=*/true);
	Scenario->Step(TEXT("空中特殊攻击落地"), [](const FPlayer& P)
	{
		if (!P.Idle() || !P.Has(State_OnGround)) return false;
		P.Resource(UADFeixueAttributeSet::GetChillAttribute(), 0.f);
		P.Resource(UADFeixueAttributeSet::GetPreHeavyPowerAttribute(), 1.f);
		P.Resource(UADFeixueAttributeSet::GetHeavyPowerAttribute(), 2.f);
		P.Test->TestTrue(TEXT("恢复 Walking"), P.Hero->GetCharacterMovement()->IsMovingOnGround());
		const auto Air = P.Hero->GetAerialCombatComponent()->GetSnapshot();
		P.Test->TestTrue(TEXT("落地结束当前空战周期并允许下一次升空"), Air.Phase == EADAerialCombatPhase::Grounded
			&& !Air.bComboConsumed && Air.ActiveActionSerial == INDEX_NONE && !Air.ComboFamilyTag.IsValid());
		return true;
	});
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADProjectileWindowTest, "ActionDemo.Combat.PIE.ProjectileWindow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FADProjectileWindowTest::RunTest(const FString& Parameters)
{
	using namespace ADGameplayTags;
	using namespace ADFeixuePIE;
	auto* Scenario = Start(this);
	Scenario->Step(TEXT("在攻击距离外固定目标"), [](const FPlayer& P)
	{
		auto* Enemy = P.GetEnemy();
		if (!Enemy) return false;
		Enemy->SetActorLocation(P.Origin + FVector(650., 0., 0.));
		P.Hero->GetTargetingComponent()->SetCurrentTarget(Enemy);
		P.Input(Input_Attack_Light);
		return true;
	});
	Scenario->Step(TEXT("窗口内生成、重叠和回收"), [](const FPlayer& P)
	{
		if (!P.In(Ability_CommonAttack_1)) return false;
		auto* Montage = P.Anim->GetCurrentActiveMontage();
		auto* Target = P.GetEnemy();
		if (!Montage || !Target || P.Combat->GetCurrentActionTargetCharacter() != Target) return false;
		auto* TargetASC = Target->GetADAbilitySystemComponent();
		const auto Health = UADBaseAttributeSet::GetHealthAttribute();
		const float Before = TargetASC->GetNumericAttribute(Health);
		auto* Detection = P.Hero->GetHitDetectionComponent();
		auto* Profile = NewObject<UADHitDetectionProfile>();
		Profile->Mode = EADHitDetectionMode::WindowBoundProjectile;
		Profile->ProjectileClass = AADCombatProjectile::StaticClass();
		const auto* Capsule = Target->GetCapsuleComponent();
		const FVector Surface = Capsule->GetComponentLocation() - FVector::ForwardVector * Capsule->GetScaledCapsuleRadius();
		Profile->ProjectileSpawnOffset.SetLocation(P.Hero->GetActorTransform().InverseTransformPosition(Surface - FVector(4., 0., 0.)));
		auto* Notify = NewObject<UADAnimNotifyState_HitDetection>();
		constexpr int32 Id = MAX_int32 - 1;
		auto Open = [&] { Detection->BeginHitWindow(Id, Montage, Profile, P.Hero->GetMesh(), Notify); };
		int32 Count = 0;
		FADCombatHitEventData Contact;
		auto& Events = TargetASC->GenericGameplayEventCallbacks.FindOrAdd(Event_Hit_Confirm);
		const auto Handle = Events.AddLambda([&](const FGameplayEventData* Event)
		{
			if (const auto* Payload = Cast<UADCombatHitEventPayload>(Event->OptionalObject2))
			{
				++Count;
				Contact = Payload->HitData;
				Detection->EndHitWindow(Id, Montage);
			}
		});
		Open();
		TargetASC->GenericGameplayEventCallbacks.FindChecked(Event_Hit_Confirm).Remove(Handle);
		P.Test->TestEqual(TEXT("贴身生成同步结算一次"), Count, 1);
		P.Test->TestTrue(TEXT("投射物结算后可立即结束窗口"), TargetASC->GetNumericAttribute(Health) < Before);
		P.Test->TestTrue(TEXT("非扫掠重叠保留原始 Hit 并还原表面位置与法线"), Contact.bHitLockedTarget
			&& Contact.HitResult.ImpactPoint.IsNearlyZero() && Contact.HitLocation.Equals(Surface, .1)
			&& Contact.HitNormal.Equals(-FVector::ForwardVector, .01));

		// 销毁旧弹体时立即用同一通知 ID 开新窗口，外层清理不得误删它。
		UWorld* World = P.Hero->GetWorld();
		auto FindProjectile = [&]() -> AADCombatProjectile*
		{
			for (TActorIterator<AADCombatProjectile> It(World); It; ++It)
			{
				if (It->GetOwner() == P.Hero && IsValid(*It)) return *It;
			}
			return nullptr;
		};
		P.Test->TestNull(TEXT("同步重叠不残留弹体"), FindProjectile());
		Profile->ProjectileSpawnOffset.SetLocation(FVector(100., 0., 250.));
		Open();
		auto* First = FindProjectile();
		if (!P.Test->TestNotNull(TEXT("在空中创建弹体"), First)) return true;
		const auto Reopen = World->AddOnActorDestroyedHandler(FOnActorDestroyed::FDelegate::CreateLambda(
			[&](AActor* Actor) { if (Actor == First) Open(); }));
		Detection->EndHitWindow(Id, Montage);
		World->RemoveOnActorDestroyedHandler(Reopen);
		auto* Next = FindProjectile();
		P.Test->TestTrue(TEXT("新弹体拥有独立窗口"), Next && Next != First);
		Detection->ResetHitWindows();
		P.Test->TestNull(TEXT("重置清理重新打开的窗口"), FindProjectile());

		// 创建弹体期间只替换窗口，保持动作、播放和通知 ID 全部不变。
		auto* Melee = NewObject<UADHitDetectionProfile>();
		Melee->Volumes.AddDefaulted_GetRef().LocalTransform.SetTranslation(FVector(0., 0., 500.));
		bool bReplaced = false;
		const auto SwapWindow = World->AddOnActorPreSpawnInitialization(FOnActorSpawned::FDelegate::CreateLambda(
			[&](AActor* Actor)
			{
				if (!Actor->IsA<AADCombatProjectile>() || bReplaced) return;
				bReplaced = true;
				Detection->EndHitWindow(Id, Montage);
				Detection->BeginHitWindow(Id, Montage, Melee, P.Hero->GetMesh(), Notify);
			}));
		Open();
		World->RemoveOnActorPreSpawnInitialization(SwapWindow);
		P.Test->TestTrue(TEXT("创建回调已经替换窗口"), bReplaced);
		P.Test->TestNull(TEXT("旧弹体不能挂到同编号的新近战窗口"), FindProjectile());
		Detection->EndHitWindow(Id, Montage);
		Target->Destroy();
		P.Test->TestNull(TEXT("冻结目标销毁后不可再解引用"), P.Combat->GetCurrentActionTargetCharacter());
		return true;
	});
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADFeixueTargetSwitchTest, "ActionDemo.Feixue.PIE.TargetSwitch",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FADFeixueTargetSwitchTest::RunTest(const FString& Parameters)
{
	using namespace ADGameplayTags;
	using namespace ADFeixuePIE;
	auto* Scenario = Start(this, false, TEXT("/Game/ActionDemo/Maps/CombatTestMap"));
	auto Targets = MakeShared<TArray<TWeakObjectPtr<AADEnemyCharacter>>>();
	Scenario->Step(TEXT("三名候选按镜头从左到右排开"), [Targets](const FPlayer& P)
	{
		FRotator Yaw(0., P.PC->PlayerCameraManager->GetCameraRotation().Yaw, 0.);
		for (TActorIterator<AADEnemyCharacter> It(P.Hero->GetWorld()); It; ++It)
		{
			const FVector Offset(650., (Targets->Num() - 1) * 260., 0.);
			It->SetActorLocation(P.Origin + Yaw.RotateVector(Offset), false, nullptr, ETeleportType::TeleportPhysics);
			Targets->Add(*It);
		}
		return P.Test->TestEqual(TEXT("地图三名敌人"), Targets->Num(), 3);
	});

	// 从键事件进入 IMC，而非直接调用选敌组件。每次按下跨过一个完整输入帧再松开。
	auto Press = [Scenario, Targets](const FKey& Key, int32 Expected, const TCHAR* Label)
	{
		Scenario->Step(Label, [Key](const FPlayer& P)
		{
			P.PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Pressed, 1.f));
			return true;
		});
		Scenario->Step(TEXT("释放按键"), [Key](const FPlayer& P)
		{
			P.PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Released, 0.f));
			return true;
		});
		Scenario->Step(Label, [Targets, Expected, Label](const FPlayer& P)
		{
			const auto* Targeting = P.Hero->GetTargetingComponent();
			const bool bLocked = Expected != INDEX_NONE;
			P.Test->TestTrue(Label, bLocked
				? Targets->IsValidIndex(Expected) && (*Targets)[Expected].IsValid()
					&& Targeting->CurrentTarget == (*Targets)[Expected].Get()
				: !Targeting->HasCurrentTarget());
			P.Test->TestEqual(TEXT("视角锁和目标同步"), P.Hero->IsLookInputLocked(), bLocked);
			P.Test->TestEqual(TEXT("移动与目标同步"), P.PC->GetPlayerMovementMode() == EADPlayerMovementMode::LockOn, bLocked);
			return true;
		});
	};
	Press(EKeys::F, INDEX_NONE, TEXT("自由镜头下换目标不会擅自锁定"));
	Press(EKeys::MiddleMouseButton, 1, TEXT("中键锁定中间目标"));
	Press(EKeys::Q, 0, TEXT("切到左侧目标"));
	Press(EKeys::Q, 0, TEXT("最左侧不反跳"));
	Press(EKeys::F, 1, TEXT("向右只选相邻目标"));
	Scenario->Step(TEXT("攻击起手"), [](const FPlayer& P) { P.Input(Input_Attack_Light); return true; });
	Scenario->Step(TEXT("等待攻击冻结目标"), [Targets](const FPlayer& P)
	{
		return P.In(Ability_CommonAttack_1) && P.Combat->GetCurrentActionTargetCharacter() == (*Targets)[1].Get();
	});
	Press(EKeys::F, 2, TEXT("攻击中切换镜头目标"));
	Scenario->Step(TEXT("攻击保持原目标"), [Targets](const FPlayer& P)
	{
		P.Test->TestTrue(TEXT("目标切换不改写当前动作"), P.In(Ability_CommonAttack_1)
			&& P.Combat->GetCurrentActionTargetCharacter() == (*Targets)[1].Get());
		return true;
	});
	Scenario->Step(TEXT("动作先于收刀结束"), [](const FPlayer& P)
	{
		if (!P.Idle()) return false;
		P.Test->TestTrue(TEXT("收刀继续播放且动作目标已释放"),
			P.Anim->IsAnyMontagePlaying() && !P.Combat->GetCurrentActionTargetCharacter());
		return true;
	});
	Scenario->Step(TEXT("自然收刀后面向新目标"), [Targets](const FPlayer& P)
	{
		if (!P.Idle() || P.Anim->IsAnyMontagePlaying() || !(*Targets)[2].IsValid()) return false;
		const FVector ToTarget = ((*Targets)[2]->GetActorLocation() - P.Hero->GetActorLocation()).GetSafeNormal2D();
		return FVector::DotProduct(P.Hero->GetActorForwardVector(), ToTarget) > .995;
	});
	Press(EKeys::F, 2, TEXT("最右侧不反跳"));
	Press(EKeys::MiddleMouseButton, INDEX_NONE, TEXT("中键解除锁定"));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADFeixueControlTest, "ActionDemo.Feixue.PIE.Control",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FADFeixueControlTest::RunTest(const FString& Parameters)
{
	using namespace ADGameplayTags;
	using namespace ADFeixuePIE;
	auto* Scenario = Start(this);
	Scenario->Step(TEXT("HUD 移出并重新加入玩家视口"), [](const FPlayer& P)
	{
		auto* Model = P.HUD->GetCombatViewModel();
		P.HUD->RemoveFromParent();
		P.Test->TestTrue(TEXT("重新显示 HUD"), P.HUD->AddToPlayerScreen());
		P.Test->TestTrue(TEXT("重建后恢复同一数据源"), P.HUD->GetCombatViewModel() == Model);
		P.Test->TestTrue(TEXT("重建后恢复槽位订阅"), Model->OnAttributeStateChanged.IsBound());
		return true;
	});
	Scenario->Step(TEXT("锁敌起手"), [](const FPlayer& P)
	{
		TActorIterator<AADEnemyCharacter> Enemy(P.Hero->GetWorld());
		if (!Enemy) return false;
		Enemy->SetActorLocation(P.Hero->GetActorLocation() + FVector(850, 0, 0));
		P.Hero->GetTargetingComponent()->SetCurrentTarget(*Enemy);
		P.Test->TestTrue(TEXT("移动改用锁定映射"), P.PC->GetPlayerMovementMode() == EADPlayerMovementMode::LockOn);
		P.Input(Input_Attack_Light);
		return true;
	});
	Scenario->Step(TEXT("普攻后摇"), [](const FPlayer& P) { return P.In(Ability_CommonAttack_1); });
	Scenario->Step(TEXT("收刀未结束"), [](const FPlayer& P)
	{
		if (!P.Idle()) return false;
		P.Test->TestTrue(TEXT("动作结束后仍有收刀动画"), P.Anim->IsAnyMontagePlaying());
		P.Hero->SetActorRotation(FRotator(0., 90., 0.));
		return true;
	});
	Scenario->Step(TEXT("收刀不强制转身"), [](const FPlayer& P)
	{
		P.Test->TestTrue(TEXT("收刀不被锁定朝向覆盖"), P.Hero->GetActorRotation().Yaw > 85.);
		P.Anim->Montage_Stop(.2f);
		return true;
	});
	Scenario->Step(TEXT("Blend Out"), [](const FPlayer& P)
	{
		P.Test->TestTrue(TEXT("混出时保持朝向"), P.Anim->IsAnyMontagePlaying() && P.Hero->GetActorRotation().Yaw > 85.);
		return true;
	});
	Scenario->Step(TEXT("锁定行走恢复"), [](const FPlayer& P)
	{
		if (P.Anim->IsAnyMontagePlaying() || FMath::Abs(P.Hero->GetActorRotation().Yaw) > 20.) return false;
		P.Input(Input_Dodge);
		return true;
	});
	Scenario->Step(TEXT("闪避"), [](const FPlayer& P)
	{
		if (!P.Anim->IsAnyMontagePlaying()) return false;
		P.Test->TestFalse(TEXT("无来袭不误判完美闪避"), P.Has(State_Dodge_Perfect));
		P.Hero->SetActorRotation(FRotator(0., 90., 0.));
		return true;
	});
	Scenario->Step(TEXT("闪避朝向"), [](const FPlayer& P)
	{
		P.Test->TestTrue(TEXT("闪避期间保留自身朝向"), P.Hero->GetActorRotation().Yaw > 85.);
		P.Test->TestTrue(TEXT("闪避期间目标与视角锁持续"), P.Hero->GetTargetingComponent()->HasCurrentTarget() && P.Hero->IsLookInputLocked());
		return true;
	});
	Scenario->Step(TEXT("跳跃起手"), [](const FPlayer& P)
	{
		if (P.Anim->IsAnyMontagePlaying()) return false;
		P.Input(Input_Jump);
		return true;
	});
	Scenario->Step(TEXT("跳跃朝向"), [](const FPlayer& P)
	{
		if (!P.Has(State_InAir) || !P.Anim->IsAnyMontagePlaying()) return false;
		P.Hero->SetActorRotation(FRotator(0., 90., 0.));
		return true;
	});
	Scenario->Step(TEXT("跳跃后空中普攻"), [](const FPlayer& P)
	{
		P.Test->TestTrue(TEXT("跳跃不覆盖朝向"), P.Hero->GetActorRotation().Yaw > 85.);
		P.Input(Input_Attack_Light);
		return true;
	});
	Scenario->Step(TEXT("空中普攻启动"), [](const FPlayer& P) { return P.In(Ability_CommonAirAttack); });
	Scenario->Step(TEXT("落地疾跑"), [](const FPlayer& P)
	{
		if (!P.Idle() || !P.Has(State_OnGround)) return false;
		P.Input(Input_Sprint);
		return true;
	});
	Scenario->Step(TEXT("疾跑释放和失焦"), [](const FPlayer& P)
	{
		if (!P.Has(State_Sprint) || !P.Hero->GetCharacterMovement()->bOrientRotationToMovement)
		{
			P.Input(Input_Sprint);
			return false;
		}
		P.Test->TestTrue(TEXT("疾跑期间保留锁定"), P.Hero->GetTargetingComponent()->HasCurrentTarget());
		auto* Queue = P.Hero->GetAbilityQueueComponent();
		Queue->PressInput(Input_Attack_Trigger);
		Queue->BufferInputTag(Input_Attack_Light);
		static_cast<APlayerController*>(P.PC)->FlushPressedKeys();
		P.Test->TestFalse(TEXT("失焦清按住"), Queue->GetHeldInput(Input_Attack_Trigger).bHeld);
		P.Test->TestFalse(TEXT("失焦清缓冲"), Queue->HasBufferedInput());
		P.Test->TestFalse(TEXT("失焦取消不跟踪 Held 的疾跑"), P.Has(State_Sprint));
		return true;
	});
	Scenario->Step(TEXT("重新疾跑"), [](const FPlayer& P)
	{
		if (P.Hero->GetCharacterMovement()->bOrientRotationToMovement) return false;
		P.Input(Input_Sprint);
		return true;
	});
	Scenario->Step(TEXT("换 Pawn"), [](const FPlayer& P)
	{
		if (!P.Has(State_Sprint)) return false;
		auto* Camera = P.Hero->GetCombatCameraComponent();
		auto* Montage = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/ActionDemo/Characters/Feixue/Animations/Montages/AM_Feixue_Attack_1"));
		Camera->BeginCameraFrame(9001, Montage, nullptr, nullptr, 1.f, true, 0);
		Camera->BeginCameraFrame(9002, Montage, nullptr, nullptr, 1.f, true, 0);
		P.Hero->GetTargetingComponent()->ClearCurrentTarget();
		Camera->EndCameraFrame(9001, Montage);
		P.Test->TestTrue(TEXT("解锁与一个特写结束仍保留另一个视角锁"), P.Hero->IsLookInputLocked());
		P.PC->UnPossess();
		P.Test->TestFalse(TEXT("解除占有取消疾跑"), P.Has(State_Sprint));
		P.Test->TestFalse(TEXT("解除占有清理视角锁"), P.Hero->IsLookInputLocked());
		P.Test->TestFalse(TEXT("解除占有清理 UI"), P.HUD->GetCombatViewModel()->HasSnapshot() || P.HUD->IsVisible());
		P.PC->Possess(P.Hero);
		return true;
	});
	Scenario->Step(TEXT("重新占有"), [](const FPlayer& P)
	{
		P.Test->TestTrue(TEXT("重新绑定 HUD"), P.HUD->IsVisible() && P.HUD->GetCombatViewModel()->HasSnapshot());
		P.Test->TestTrue(TEXT("回到自由移动"), P.PC->GetPlayerMovementMode() == EADPlayerMovementMode::Free);
		P.Input(Input_Attack_Light);
		return true;
	});
	Scenario->Step(TEXT("重新占有可攻击"), [](const FPlayer& P) { return P.In(Ability_CommonAttack_1); });
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADBaseManPIETest, "ActionDemo.Combat.PIE.BaseMan",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FADBaseManPIETest::RunTest(const FString& Parameters)
{
	using namespace ADGameplayTags;
	using namespace ADFeixuePIE;
	auto* Scenario = Start(this);
	Scenario->Step(TEXT("换到 BaseMan"), [](const FPlayer& P)
	{
		UClass* Class = LoadClass<AADPlayerCharacter>(nullptr,
			TEXT("/Game/ActionDemo/Characters/BaseMan/Blueprints/BP_BaseMan.BP_BaseMan_C"));
		if (!P.Test->TestNotNull(TEXT("BaseMan 类"), Class)) return true;
		auto* Pawn = P.Hero->GetWorld()->SpawnActor<AADPlayerCharacter>(Class, P.Origin + FVector(0., 400., 0.), FRotator::ZeroRotator);
		if (!P.Test->TestNotNull(TEXT("BaseMan 实例"), Pawn)) return true;
		P.PC->Possess(Pawn);
		return true;
	});
	Scenario->Step(TEXT("BaseMan 装配"), [](const FPlayer& P)
	{
		if (P.Hero->GetCharacterDefinition()->GetFName() != TEXT("DA_BaseManDefinition")
			|| !P.Has(State_OnGround) || !P.Hero->GetCombatStateTreeComponent()->IsRunning()) return false;
		P.Input(Input_Attack_Light);
		return true;
	});
	Scenario->Combo(Ability_CommonAttack_1, Ability_CommonAttack_2);
	Scenario->Combo(Ability_CommonAttack_2, Ability_CommonAttack_3);
	Scenario->Step(TEXT("BaseMan 三段完成后回到 Idle"), [](const FPlayer& P)
	{
		if (P.Combat->HasActiveAction() || !P.Hero->GetCombatStateTreeComponent()->GetActiveStateNames().Contains(TEXT("Idle"))) return false;
		P.Test->TestFalse(TEXT("三段完成回收连段窗口"), P.Has(Window_Combo));
		P.Input(Input_Attack_Light);
		return true;
	});
	Scenario->Step(TEXT("BaseMan 窗口内闪避取消"), [](const FPlayer& P)
	{
		if (!P.In(Ability_CommonAttack_1) || !P.AtWindow()) return false;
		P.Input(Input_Dodge);
		return true;
	});
	Scenario->Step(TEXT("BaseMan 闪避完成交接"), [](const FPlayer& P)
	{
		if (P.Combat->HasActiveAction()) return false;
		P.Test->TestFalse(TEXT("取消回收窗口"), P.Has(Window_Combo));
		if (!P.ASC->QueryAbilityAvailabilityByActionTag(Ability_Dodge).bIsActive) return false;
		const auto* Montage = P.Anim->GetCurrentActiveMontage();
		P.Test->TestTrue(TEXT("无方向输入使用后撤"), Montage && Montage->GetFName() == TEXT("Anim_ARPGSamurai_Dodge_Montage"));
		return true;
	});
	Scenario->Step(TEXT("BaseMan 后撤收尾后向前闪避"), [](const FPlayer& P)
	{
		if (P.ASC->QueryAbilityAvailabilityByActionTag(Ability_Dodge).bIsActive || P.Anim->IsAnyMontagePlaying()) return false;
		const auto* Move = LoadObject<UInputAction>(nullptr, TEXT("/Game/ActionDemo/Input/Player/IA_Move"));
		auto* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(P.PC->GetLocalPlayer());
		if (!P.Test->TestTrue(TEXT("移动输入装配"), Move && Subsystem)) return true;
		Subsystem->InjectInputForAction(Move, FInputActionValue(FVector2D(0., 1.)), {}, {});
		if (P.Hero->GetLastMovementInputVector().IsNearlyZero()) return false;
		P.Input(Input_Dodge);
		return true;
	});
	Scenario->Step(TEXT("BaseMan 有输入选择前闪"), [](const FPlayer& P)
	{
		if (!P.ASC->QueryAbilityAvailabilityByActionTag(Ability_Dodge).bIsActive) return false;
		const auto* Montage = P.Anim->GetCurrentActiveMontage();
		P.Test->TestTrue(TEXT("前闪采用独立根运动"), Montage && Montage->GetFName() == TEXT("AM_Shared_Dodge_Forward"));
		return true;
	});
	Scenario->Step(TEXT("BaseMan 前闪自然结束"), [](const FPlayer& P)
	{
		return !P.ASC->QueryAbilityAvailabilityByActionTag(Ability_Dodge).bIsActive
			&& !P.Anim->IsAnyMontagePlaying() && P.Hero->GetCombatStateTreeComponent()->GetActiveStateNames().Contains(TEXT("Idle"));
	});
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADFeixueDefenseTest, "ActionDemo.Feixue.PIE.Defense",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FADFeixueDefenseTest::RunTest(const FString& Parameters)
{
	using namespace ADGameplayTags;
	using namespace ADFeixuePIE;
	auto* Scenario = Start(this, true);
	Scenario->Step(TEXT("普通近战即将接触时闪避"), [](const FPlayer& P)
	{
		if (P.PrepareIncoming()) P.Input(Input_Dodge);
		return true;
	});
	Scenario->Step(TEXT("成功闪避登记一次"), [](const FPlayer& P)
	{
		if (!P.Has(State_Dodge_Perfect)) return false;
		auto* Enemy = P.GetEnemy();
		if (!P.Test->TestNotNull(TEXT("完美闪避来源"), Enemy)) return true;
		P.Test->TestTrue(TEXT("完美闪避正常保留无敌窗"), P.Has(Status_Invincible));
		P.Test->TestEqual(TEXT("角色自身获得慢放"), P.Hero->CustomTimeDilation, .2f);
		P.Test->TestEqual(TEXT("来袭者获得慢放"), Enemy->CustomTimeDilation, .2f);
		P.Test->TestFalse(TEXT("完美闪避不会冻结动作"), Enemy->GetEnemyHitReactionComponent()->IsActionFrozen());
		P.Test->TestFalse(TEXT("真实已登记窗口不可再次奖励"), P.Hero->GetDefenseComponent()->QueryIncomingHits(.2f).bSucceeded);
		return true;
	});
	Scenario->Step(TEXT("完美闪避奖励到期"), [](const FPlayer& P)
	{
		if (P.ASC->QueryAbilityAvailabilityByActionTag(Ability_Dodge).bIsActive || P.Anim->IsAnyMontagePlaying()) return false;
		P.Test->TestFalse(TEXT("闪避结果和无敌均已清除"), P.Has(State_Dodge_Perfect) || P.Has(Status_Invincible));
		P.Test->TestEqual(TEXT("闪避后恢复角色时间"), P.Hero->CustomTimeDilation, 1.f);
		if (auto* Enemy = P.GetEnemy())
		{
			P.Test->TestEqual(TEXT("闪避后恢复来袭者时间"), Enemy->CustomTimeDilation, 1.f);
			Enemy->GetADAbilitySystemComponent()->CancelAllAbilities();
			Enemy->SetActorLocation(P.Origin + FVector(-1900., 0., 0.));
		}
		P.Hero->SetActorLocation(P.Origin, false, nullptr, ETeleportType::TeleportPhysics);
		P.ASC->SetNumericAttributeBase(UADFeixueAttributeSet::GetChillAttribute(), 99.f);
		P.Input(Input_Attack_Light);
		return true;
	});
	Scenario->Step(TEXT("Chill 99 的 Shift 输入"), [](const FPlayer& P)
	{
		if (!P.In(Ability_BurstAttack_1)) return false;
		P.Resource(UADFeixueAttributeSet::GetChillAttribute(), 99.f);
		P.Input(Input_Dodge);
		P.Input(Input_StartSpAttack);
		return true;
	});
	Scenario->Step(TEXT("Chill 99 走普通闪避"), [](const FPlayer& P)
	{
		if (!P.ASC->QueryAbilityAvailabilityByActionTag(Ability_Dodge).bIsActive) return false;
		P.Test->TestFalse(TEXT("闪避取消攻击且不误发特殊攻击"), P.Combat->HasActiveAction());
		P.Test->TestFalse(TEXT("无来袭不获得完美奖励"), P.Has(State_Dodge_Perfect));
		return true;
	});
	Scenario->Step(TEXT("Chill 100 的轻攻击"), [](const FPlayer& P)
	{
		if (!P.Idle() || P.Anim->IsAnyMontagePlaying()) return false;
		P.ASC->SetNumericAttributeBase(UADFeixueAttributeSet::GetChillAttribute(), 100.f);
		P.Hero->SetActorLocation(P.Origin, false, nullptr, ETeleportType::TeleportPhysics);
		P.Hero->SetActorRotation(FRotator::ZeroRotator);
		P.Input(Input_Attack_Light);
		return true;
	});
	Scenario->Special(Ability_BurstAttack_1);
	Scenario->Step(TEXT("Shift 选择特殊攻击"), [](const FPlayer& P)
	{
		if (!P.In(Ability_BurstSpAttack_1) || !P.AtWindow()) return false;
		P.Test->TestFalse(TEXT("特殊攻击与闪避互斥"), P.ASC->QueryAbilityAvailabilityByActionTag(Ability_Dodge).bIsActive);
		P.Resource(UADFeixueAttributeSet::GetChillAttribute(), 100.f);
		if (P.PrepareIncoming()) P.Input(Input_Attack_Light);
		return true;
	});
	Scenario->Step(TEXT("特殊攻击二段启动弹刀"), [](const FPlayer& P)
	{
		if (!P.In(Ability_BurstSpAttack_2)) return false;
		auto* Enemy = P.GetEnemy();
		if (!P.Test->TestNotNull(TEXT("特殊攻击来袭者"), Enemy)) return true;
		P.Resource(UADFeixueAttributeSet::GetChillAttribute(), 0.f);
		P.Test->TestTrue(TEXT("二段冻结来袭者"), Enemy->GetEnemyHitReactionComponent()->IsActionFrozen());
		P.Test->TestEqual(TEXT("二段弹刀成功音"), P.Hero->GetCombatAudioComponent()->DebugLastVariantEventId,
			FName(TEXT("Defense.Parry.Success")));
		P.Test->TestFalse(TEXT("奖励不重复登记"), P.Hero->GetDefenseComponent()->QueryIncomingHits(.15f).bSucceeded);
		return true;
	});
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADFeixueCinematicTest, "ActionDemo.Feixue.PIE.Cinematic",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FADFeixueCinematicTest::RunTest(const FString& Parameters)
{
	using namespace ADGameplayTags;
	using namespace ADFeixuePIE;
	// 不同宽高比下至少容纳设计画布，底部三个区域才能使用各自的锚点。
	for (const FIntPoint Size : {FIntPoint(721, 241), FIntPoint(1024, 768), FIntPoint(1280, 720), FIntPoint(2560, 1080)})
	{
		const float Scale = GetDefault<UUserInterfaceSettings>()->GetDPIScaleBasedOnSize(Size);
		TestTrue(TEXT("HUD 设计画布在视口内"), Scale > 0.f && Scale * 1920.f <= Size.X + 1.f && Scale * 1080.f <= Size.Y + 1.f);
	}
	auto* Scenario = Start(this);
	Scenario->Step(TEXT("同一 Rig 多窗口与重新进入"), [](const FPlayer& P)
	{
		auto* Montage = LoadObject<UAnimMontage>(nullptr,
			TEXT("/Game/ActionDemo/Characters/Feixue/Animations/Montages/AM_Feixue_Attack04Pro"));
		if (!P.Test->TestNotNull(TEXT("四段重击"), Montage)) return true;
		const UADAnimNotifyState_CameraFrame* Frame = nullptr;
		for (const auto& Event : Montage->Notifies)
		{
			const auto* Notify = Cast<UADAnimNotifyState_CameraFrame>(Event.NotifyStateClass);
			if (Notify && Notify->ParameterProviderClass && Notify->CameraRig) Frame = Notify;
		}
		if (!P.Test->TestNotNull(TEXT("重击真实参数提供者"), Frame)) return true;
		auto* Camera = P.Hero->GetCombatCameraComponent();
		auto Begin = [&](int32 Id, int32 Order, float Time)
		{
			Camera->BeginCameraFrame(Id, Montage, Frame->CameraRig, Frame->ParameterProviderClass, 1.f, true, Order);
			Camera->UpdateCameraFrame(Id, Montage, Time);
			FVector Value(0.);
			P.Test->TestTrue(TEXT("提供者写入共享表"), P.ReadAttackOffset(Value));
			return Value;
		};
		const FVector First = Begin(8001, 5, .25f);
		const FVector Second = Begin(8002, 5, .5f);
		Camera->UpdateCameraFrame(8001, Montage, .6f);
		P.Test->TestTrue(TEXT("同一 Rig 的参数随窗口进度更新"), !First.Equals(Second) && !Second.ContainsNaN());
		FVector Value = FVector::ZeroVector;
		P.Test->TestTrue(TEXT("低优先级更新不能覆盖新实例"), P.ReadAttackOffset(Value) && Value.Equals(Second));
		Camera->EndCameraFrame(8002, Montage);
		P.Test->TestTrue(TEXT("旧实例继续驱动相机"), P.Hero->IsLookInputLocked() && P.ReadAttackOffset(Value));
		const FVector Restored = Value;
		P.Test->TestTrue(TEXT("恢复旧实例时使用更新后的时间"), !Restored.Equals(First) && !Restored.Equals(Second));
		Camera->EndCameraFrame(8001, Montage);
		P.Test->TestFalse(TEXT("全部结束后释放锁"), P.Hero->IsLookInputLocked());
		FVector DefaultOffset = FVector::ZeroVector;
		P.Test->TestTrue(TEXT("最后一帧后存在默认值"), P.ReadAttackOffset(Value, &DefaultOffset));
		P.Test->AddInfo(FString::Printf(TEXT("Rig samples first=%s second=%s restored=%s default=%s"),
			*First.ToString(), *Second.ToString(), *Restored.ToString(), *Value.ToString()));
		P.Test->TestTrue(TEXT("退出动作后恢复初始偏移"), Value.Equals(DefaultOffset, .1));
		return true;
	});
	for (int32 Pass = 0; Pass < 4; ++Pass)
	{
		Scenario->Step(TEXT("四个方向锁定目标后释放特写"), [Pass](const FPlayer& P)
		{
			if (!P.Idle() || !P.Has(State_OnGround)) return false;
			auto* Enemy = P.GetEnemy();
			if (!P.Test->TestNotNull(TEXT("锁敌对象"), Enemy)) return true;
			P.Hero->SetActorLocation(P.Origin, false, nullptr, ETeleportType::TeleportPhysics);
			const FRotator Facing(0., Pass * 90., 0.);
			P.Hero->SetActorRotation(Facing);
			P.PC->SetControlRotation(Facing);
			Enemy->SetActorLocation(P.Origin + Facing.Vector() * 350.);
			if (!Enemy->GetADAbilitySystemComponent()->HasMatchingGameplayTag(Status_Invincible))
			{
				Enemy->GetADAbilitySystemComponent()->AddLooseGameplayTag(Status_Invincible);
			}
			return true;
		});
		Scenario->Step(TEXT("等待相机朝向同步后锁定"), [Pass](const FPlayer& P)
		{
			auto* Enemy = P.GetEnemy();
			if (!Enemy) return false;
			if (FVector::DotProduct(P.PC->PlayerCameraManager->GetCameraRotation().Vector(),
				FRotator(0., Pass * 90., 0.).Vector()) < .85) return false;
			P.Hero->GetTargetingComponent()->SetCurrentTarget(Enemy);
			P.Test->TestTrue(TEXT("特写前锁定目标"), P.Hero->GetTargetingComponent()->HasCurrentTarget());
			if (!P.Has(Status_Mechanic_Feixue_LiberationReady))
			{
				P.ASC->ApplyGameplayEffectToSelf(GetDefault<UADGameplayEffect_FeixueLiberationReady>(), 1.f, P.ASC->MakeEffectContext());
			}
			P.Input(Input_Liberation);
			return true;
		});
		Scenario->Step(TEXT("特写接管视角和控制"), [Pass](const FPlayer& P)
		{
			if (!P.In(Ability_StyleSwitch_EnterBurst) || P.Anim->Montage_GetPosition(nullptr) < .8f) return false;
			P.CheckSequence(true);
			const FVector Offset = P.PC->PlayerCameraManager->GetCameraLocation() - P.Hero->GetActorLocation();
			P.Test->TestTrue(TEXT("相机随角色定位且未离开战斗区域"), !Offset.ContainsNaN() && Offset.Size() < 2000.);
			P.Test->AddInfo(FString::Printf(TEXT("Cinematic pass=%d yaw=%.1f relative=%s"), Pass,
				P.Hero->GetActorRotation().Yaw, *P.Hero->GetActorRotation().UnrotateVector(Offset).ToString()));
			ADCaptureCombatFrame(*FString::Printf(TEXT("CinematicYaw%d.png"), Pass * 90));
			return true;
		});
		Scenario->Step(TEXT("取消、解除占有或死亡"), [Pass](const FPlayer& P)
		{
			if (Pass == 2)
			{
				P.PC->UnPossess();
				P.Test->TestFalse(TEXT("解除占有立即归还移动和视角锁"), P.PC->IsMoveInputIgnored() || P.Hero->IsLookInputLocked());
				P.Test->TestFalse(TEXT("旧特写已结束"), P.Hero->GetCombatSequenceComponent()->IsCombatSequenceActive());
				P.PC->Possess(P.Hero);
			}
			else if (Pass == 3)
			{
				P.Hero->HandleDeath();
				P.Test->TestTrue(TEXT("死亡清理动作"), P.Hero->IsDead() && !P.Combat->HasActiveAction());
			}
			else
			{
				P.ASC->CancelAllAbilities();
			}
			return true;
		});
		Scenario->Step(TEXT("特写还原"), [Pass](const FPlayer& P)
		{
			if (P.Hero->GetCombatSequenceComponent()->IsCombatSequenceActive()) return false;
			P.CheckSequence(false, Pass < 2);
			if (Pass < 2) P.Test->TestTrue(TEXT("中断不丢失原锁定"), P.Hero->GetTargetingComponent()->HasCurrentTarget());
			P.Hero->GetTargetingComponent()->ClearCurrentTarget();
			P.Test->TestFalse(TEXT("清除原锁定后无残留视角锁"), P.Hero->IsLookInputLocked());
			return true;
		});
	}
	return true;
}

#endif
