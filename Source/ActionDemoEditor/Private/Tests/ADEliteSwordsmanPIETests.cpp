#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Tests/ADCombatPIECommands.h"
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
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/Combat/ADCombatHitTypes.h"
#include "Components/VFX/ADCombatVFXComponent.h"
#include "NiagaraComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "Core/Tags/ADGameplayTags.h"

namespace
{
/** 记录精英对飞雪的真实命中事件。指定招式后，逐刀比较实际姿态、预测姿态和接触位置。 */
class FEliteHitObserver
{
public:
	~FEliteHitObserver()
	{
		if (TargetASC.IsValid())
		{
			if (auto* Events = TargetASC->GenericGameplayEventCallbacks.Find(ADGameplayTags::Event_Hit_Confirm))
			{
				Events->Remove(HitHandle);
			}
		}
	}

	void Observe(AADEnemyCharacter* Enemy, AADPlayerCharacter* Player)
	{
		Source = Enemy;
		TargetASC = Player->GetADAbilitySystemComponent();
		HitHandle = TargetASC->GenericGameplayEventCallbacks.FindOrAdd(ADGameplayTags::Event_Hit_Confirm)
			.AddLambda([this](const FGameplayEventData* Event)
		{
			const auto* Payload = Cast<UADCombatHitEventPayload>(Event->OptionalObject2);
			if (!Payload || Payload->HitData.InstigatorCharacter != Source.Get()) return;
			++TotalContacts;
			const auto& Hit = Payload->HitData;
			if (!Data.IsValid() || Hit.SourceActionSerial != Serial) return;
			const auto* Capsule = Hit.TargetCharacter->GetCapsuleComponent();
			const FVector Center = Capsule->GetComponentLocation();
			const FVector Axis = Capsule->GetUpVector() * Capsule->GetScaledCapsuleHalfHeight_WithoutHemisphere();
			const double Distance = FMath::PointDistToSegment(Hit.HitLocation, Center - Axis, Center + Axis);
			SurfaceError = FMath::Max(SurfaceError, FMath::Abs(Distance - Capsule->GetScaledCapsuleRadius()));
			bContactsValid &= Hit.HitNormal.IsNormalized() && Hit.WindowIdentity.IsValid();
			Hits.AddUnique(Hit.WindowIdentity);
			++Contacts;
		});
	}

	int32 GetTotalContacts() const { return TotalContacts; }

	bool Begin()
	{
		const auto Context = Source->GetCombatComponent()->GetCombatSnapshot();
		Serial = Context.CurrentActionSerial;
		const auto* Ability = Context.CurrentActionAbilityClass
			? Cast<UADGameplayAbility_AttackBase>(Context.CurrentActionAbilityClass->GetDefaultObject()) : nullptr;
		Data = Ability && Ability->ActionData ? Ability->ActionData->AttackPredictionData.Get() : nullptr;
		if (!Data.IsValid() || Data->Windows.IsEmpty()) return false;
		SampledWindows.Reset();
		Hits.Reset();
		Contacts = Samples = 0;
		NearError = TipError = SurfaceError = 0.;
		bContactsValid = true;
		return true;
	}

	void Sample()
	{
		if (!Data.IsValid() || !Source.IsValid()) return;
		const auto* Mesh = Source->GetMesh();
		const auto* Anim = Mesh->GetAnimInstance();
		if (!Anim || !Anim->GetActiveInstanceForMontage(Data->Montage)) return;
		const float Position = Anim->Montage_GetPosition(Data->Montage);
		for (const auto& Window : Data->Windows)
		{
			if (Position < Window.Start || Position >= Window.End || Window.Profile->Volumes.Num() != 1) continue;
			const auto& Volume = Window.Profile->Volumes[0];
			FTransform Baked;
			if (!Mesh->DoesSocketExist(Volume.AnchorName) || !Window.SampleAnchor(Position, 0, false, Baked)) continue;
			const FTransform Expected = Volume.LocalTransform * Baked;
			const FTransform Actual = Volume.LocalTransform * Mesh->GetSocketTransform(Volume.AnchorName, RTS_Component);
			const FVector HalfBlade(0., 0., Volume.BoxHalfExtent.Z);
			NearError = FMath::Max(NearError, FVector::Dist(Actual.TransformPosition(HalfBlade), Expected.TransformPosition(HalfBlade)));
			TipError = FMath::Max(TipError, FVector::Dist(Actual.TransformPosition(-HalfBlade), Expected.TransformPosition(-HalfBlade)));
			SampledWindows.Add(Window.NotifyIndex);
			++Samples;
		}
	}

	void Verify(FAutomationTestBase& Test, int32 Cap)
	{
		if (!Test.TestTrue(TEXT("结算时轨迹数据存在"), Data.IsValid())) return;
		Test.AddInfo(FString::Printf(TEXT("Blade cap=%d montage=%s windows=%d samples=%d near=%.3fcm tip=%.3fcm hits=%d surface=%.3fcm"),
			Cap, *Data->Montage->GetName(), SampledWindows.Num(), Samples, NearError, TipError, Contacts, SurfaceError));
		Test.TestEqual(TEXT("每刀实际播放时都有采样"), SampledWindows.Num(), Data->Windows.Num());
		Test.TestEqual(TEXT("每刀均应产生一次真实接触"), Contacts, Data->Windows.Num());
		Test.TestEqual(TEXT("同一窗口只应结算一次"), Contacts, Hits.Num());
		Test.TestTrue(TEXT("真实命中有合法法线和窗口，接触点位于目标表面"), bContactsValid && SurfaceError < 1.);
		Test.TestTrue(TEXT("刀刃预测与实际姿态在配置误差内"),
			FMath::Max(NearError, TipError) <= Data->Windows[0].Profile->MaxPathError);
		Data.Reset();
	}

private:
	TWeakObjectPtr<AADEnemyCharacter> Source;
	TWeakObjectPtr<UADAbilitySystemComponent> TargetASC;
	TWeakObjectPtr<UADAttackPredictionData> Data;
	FDelegateHandle HitHandle;
	TSet<int32> SampledWindows;
	TArray<FADHitWindowIdentity> Hits;
	int32 TotalContacts = 0;
	int32 Serial = INDEX_NONE, Contacts = 0, Samples = 0;
	double NearError = 0., TipError = 0., SurfaceError = 0.;
	bool bContactsValid = true;
};

class FElitePIEScenario : public IAutomationLatentCommand
{
public:
	FElitePIEScenario(FAutomationTestBase* InTest, bool bInEndurance, bool bInDefenseMatrix = false)
		: Test(InTest), bEndurance(bInEndurance), bDefenseMatrix(bInDefenseMatrix)
	{
		Deadline = FPlatformTime::Seconds() + 60.; MaxFPS = IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS")); OldFPS = MaxFPS->GetFloat();
	}
	~FElitePIEScenario() override { MaxFPS->SetWithCurrentPriority(OldFPS); }
	bool Update() override
	{
		const double Now = FPlatformTime::Seconds();
		if (Now > Deadline) { Test->AddError(FString::Printf(TEXT("Elite PIE timeout scenario=%d phase=%d"), Scenario, Phase)); return true; }
		UWorld* World = GEditor->PlayWorld; if (!World) return false;
		if (StartedAt > 0. && (!Enemy.IsValid() || !Hero.IsValid()))
		{
			Test->AddError(TEXT("场景执行期间测试角色提前失效"));
			return true;
		}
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
			if (!bDefenseMatrix)
			{
				HitObserver.Observe(Enemy.Get(), Player);
			}
			if (!bEndurance && !bDefenseMatrix)
			{
				Player->GetController()->SetControlRotation(FRotator(-14., 40., 0.));
				// 同帧播放同一招式的对照组，唯一差异是未受到霸体命中。用组件空间排除站位差。
				Twin = World->SpawnActor<AADEnemyCharacter>(Class, Origin + FVector(220, 550, 0), FRotator(0, 180, 0), Spawn);
				auto* OtherController = Twin.IsValid() ? Cast<AADEnemyAIController>(Twin->GetController()) : nullptr;
				if (!OtherController) { Test->AddError(TEXT("对照强敌装配失败")); return true; }
				OtherController->GetCombatStateTreeComponent()->StopLogic(TEXT("Elite blade comparison"));
				Twin->GetADAbilitySystemComponent()->CancelAllAbilities();
				for (auto* Mesh : {Enemy->GetMesh(), Twin->GetMesh()})
				{
					Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
					Mesh->SetForcedLOD(1);
					Mesh->bEnableUpdateRateOptimizations = false;
				}
			}
			if (!bEndurance) { Controller->GetCombatStateTreeComponent()->StopLogic(TEXT("Elite montage fixture")); Enemy->GetADAbilitySystemComponent()->CancelAllAbilities(); }
			ReadyAt = Now + .7; Deadline = Now + (bEndurance ? 220. : 200.); StartedAt = Now;
			return false;
		}
		if (Twin.IsValid() && Phase != 0) HitObserver.Sample();
		if ((Phase == 2 || Phase == 3) && Twin.IsValid() && Scenario % 5 >= 3)
		{
			CompareArmorPose();
		}
		// 冻结按世界游戏秒推进，慢放按暂停安全真实秒推进。卡顿时两种时钟不等价。
		if (World->GetTimeSeconds() < ReadyWorldTime || Now < ReadyAt) return false;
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
			constexpr int32 Caps[] = {30, 60, 120};
			if (Segment != ActiveSegment)
			{
				ActiveSegment = Segment;
				MaxFPS->SetWithCurrentPriority(float(Caps[Segment]));
			}
			else
			{
				FrameTimes[Segment].Add((Now - LastFrame) * 1000.);
			}
			LastFrame = Now;
			// 按收到目标 GAS 事件的时间分段，跨档连招中的各刀只计一次。
			CumulativeContacts[Segment] = HitObserver.GetTotalContacts();
			if (Now - StartedAt < 180.) return false;
			for (int32 I = 0; I < UE_ARRAY_COUNT(Caps); ++I)
			{
				auto& Samples = FrameTimes[I];
				if (!Test->TestTrue(TEXT("分段记录实际帧耗时"), !Samples.IsEmpty())) return true;
				Samples.Sort();
				double Total = 0.;
				for (const double Sample : Samples) Total += Sample;
				const int32 Confirmed = CumulativeContacts[I] - (I ? CumulativeContacts[I - 1] : 0);
				Test->AddInfo(FString::Printf(TEXT("Endurance cap=%d frames=%d fps=%.1f p95=%.2fms max=%.2fms contacts=%d"),
					Caps[I], Samples.Num(), 1000. * Samples.Num() / Total, Samples[FMath::CeilToInt(.95 * Samples.Num()) - 1], Samples.Last(), Confirmed));
				Test->TestTrue(*FString::Printf(TEXT("%d FPS 上限下自主攻击命中目标"), Caps[I]), Confirmed > 0);
			}
			Test->AddInfo(FString::Printf(TEXT("Endurance attacks=%d unique=%d"), StartedActions, Actions.Num()));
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
			MaxFPS->SetWithCurrentPriority(Scenario / 5 == 0 ? 30.f : Scenario / 5 == 1 ? 60.f : 120.f);
			// 近身连击、中距试探与重斩、远距突进分别在各自的 AI 选招范围内验证。
			const double Distance = Scenario % 5 == 4 ? 350. : (Scenario % 5 == 1 || Scenario % 5 == 2 ? 140. : 220.);
			Test->TestTrue(TEXT("站位位于招式距离内"), Distance >= Attack.MinDistance && Distance <= Attack.MaxDistance);
			Hero->SetActorLocation(Origin, false, nullptr, ETeleportType::TeleportPhysics);
			auto Prepare = [this, bArmored, Distance](AADEnemyCharacter* Actor, double Offset)
			{
				auto* Movement = Actor->GetCharacterMovement();
				Movement->StopMovementImmediately();
				Actor->SetActorLocationAndRotation(Origin + FVector(Distance, Offset, 0), FRotator(0, 180, 0),
					false, nullptr, ETeleportType::TeleportPhysics);
				Movement->SetMovementMode(MOVE_Walking);
				// 两组此前的行走相位和混出残留不同。同步重置基底后再启动整段真实 Montage。
				if (bArmored) Actor->GetMesh()->GetAnimInstance()->InitializeAnimation();
			};
			Prepare(Enemy.Get(), 0.);
			if (bArmored) Prepare(Twin.Get(), 550.);
			if (!Combat->TryExecuteCombatAbility(Attack.ActionTag)) { Test->AddError(FString::Printf(TEXT("Elite attack failed: %s"), *Attack.ActionTag.ToString())); return true; }
			if (!Test->TestTrue(TEXT("招式具备刀刃预测数据"), HitObserver.Begin())) return true;
			if (bArmored)
			{
				if (!Test->TestTrue(TEXT("对照组同步启动"), Twin->GetCombatComponent()->TryExecuteCombatAbility(Attack.ActionTag))) return true;
				ArmorPoseSamples = BasePoseSamples = 0;
				MaxHeadAngle = MaxBladeError = MaxPoseDrift = MaxBaseError = 0.;
			}
			Serial = Combat->GetCombatSnapshot().CurrentActionSerial; Phase = 1; ReadyAt = Now + .08; return false;
		}
		if (Phase == 1)
		{
			Test->TestTrue(TEXT("实际攻击 Montage 已启动"), Anim->GetCurrentActiveMontage() != nullptr);
			Test->TestEqual(TEXT("起手霸体与招式配置对应"), Reaction->HasAttackArmor(), bArmored);
			if (bArmored)
			{
				const FName Tell = Scenario % 5 == 3 ? FName(TEXT("Armor.Heavy")) : FName(TEXT("Armor.Dash"));
				const auto* Effect = Enemy->GetCombatVFXComponent()->DebugFindWindow(Tell, Serial);
				if (!Test->TestNotNull(TEXT("蓄力提示和当前攻击身份一致"), Effect)) return true;
				const FVector Center = Effect->GetComponentLocation();
				const FVector Above(0, 0, 200);
				FHitResult Floor;
				if (!Test->TestTrue(TEXT("起手位置下方有场地"), World->LineTraceSingleByChannel(Floor,
					Center + Above, Center - Above, ECC_Visibility, FCollisionQueryParams(SCENE_QUERY_STAT(ADCheckTell), false, Enemy.Get())))) return true;
				Test->AddInfo(FString::Printf(TEXT("Ground tell=%s initialZ=%.2f centerZ=%.2f floorZ=%.2f"),
					*Tell.ToString(), Origin.Z, Center.Z, Floor.ImpactPoint.Z));
				Test->TestTrue(TEXT("地面应在提示贴花投射范围内"), FMath::Abs(Center.Z - Floor.ImpactPoint.Z) < 12.);
				Twin->GetEnemyHitReactionComponent()->FreezeCurrentAction(.6f);
			}
			Reaction->FreezeCurrentAction(.6f);
			FrozenPosition = Anim->Montage_GetPosition(Anim->GetCurrentActiveMontage());
			bWaitedForResumeTick = false;
			FrozenClock = Enemy->GetCombatBehaviorComponent()->GetBehaviorTime(); Phase = 2; ReadyWorldTime = World->GetTimeSeconds() + .2; return false;
		}
		if (Phase == 2)
		{
			Test->TestTrue(TEXT("冻结中 Montage 不推进"), FMath::IsNearlyEqual(Anim->Montage_GetPosition(Anim->GetCurrentActiveMontage()), FrozenPosition, .001f));
			Test->TestEqual(TEXT("冻结保留原 Action Serial"), Combat->GetCombatSnapshot().CurrentActionSerial, Serial);
			Test->TestEqual(TEXT("冻结暂停战术时钟"), Enemy->GetCombatBehaviorComponent()->GetBehaviorTime(), FrozenClock);
			if (bArmored)
			{
				if (Scenario >= 10) ADCaptureCombatFrame(Scenario == 13 ? TEXT("EliteHeavy.png") : TEXT("EliteDash.png"));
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
			Phase = 3; ReadyWorldTime = World->GetTimeSeconds() + .5; return false;
		}
		if (Phase == 3)
		{
			Test->TestFalse(TEXT("冻结正常到期"), Reaction->IsActionFrozen());
			Test->TestEqual(TEXT("续招沿用原 Serial"), Combat->GetCombatSnapshot().CurrentActionSerial, Serial);
			const auto* Montage = Anim->GetCurrentActiveMontage();
			const auto* Instance = Montage ? Anim->GetActiveInstanceForMontage(Montage) : nullptr;
			if (!Test->TestTrue(TEXT("解冻恢复已登记的原播放实例"), Instance && Instance->IsPlaying()
				&& Combat->IsCurrentActionPlayback(Montage, Instance->GetInstanceID()))) return true;
			// 大帧（例如截图）可能在本次 Tick 刚好耗完冻结时间。
			// Resume 恢复播放标志，位置最迟应在下一次动画更新时推进。
			if (Instance->GetPosition() == FrozenPosition && !bWaitedForResumeTick)
			{
				bWaitedForResumeTick = true;
				ReadyWorldTime = World->GetTimeSeconds() + SMALL_NUMBER;
				return false;
			}
			if (!Test->TestTrue(FString::Printf(TEXT("解冻后 Montage 应向前推进，场景 %d"), Scenario),
				Instance->GetPosition() > FrozenPosition)) return true;
			if (bArmored)
			{
				// 覆盖局部动画的有效区间，不能仅凭反馈计数断言实际动画正确。
				if (Reaction->GetArmorHitTime() < .19f) return false;
				Test->AddInfo(FString::Printf(TEXT("Armor scenario=%d samples=%d maxHead=%.3fdeg maxBlade=%.4fcm drift=%.3fms base=%.4fcm"),
					Scenario, ArmorPoseSamples, MaxHeadAngle, MaxBladeError, MaxPoseDrift * 1000., MaxBaseError));
				Test->TestTrue(TEXT("霸体局部反馈改变头部姿势"), ArmorPoseSamples > 0 && MaxHeadAngle > .05);
				Test->TestTrue(TEXT("对照组受击前刀刃姿态一致"), BasePoseSamples > 0 && MaxBaseError < .1);
				Test->TestTrue(TEXT("对照组 Montage 相位一致"), MaxPoseDrift < .001);
				Test->TestTrue(TEXT("反馈不改变刀刃近端及尖端"), MaxBladeError < .1);
				Twin->GetCombatTimeComponent()->RequestTimedSlow(.2f, .35f);
			}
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
			// 编辑器命令可能在大帧末尾越过期限，允许角色组件在紧邻的世界 Tick 结算到期。
			if (Enemy->CustomTimeDilation != 1.f && Now <= ReadyAt + .15) return false;
			Test->TestEqual(TEXT("局部慢放独立到期"), Enemy->CustomTimeDilation, 1.f);
			Phase = 5; return false;
		}
		if (Phase == 5)
		{
			if (Combat->HasActiveAction()) return false;
			Test->TestFalse(TEXT("完整后摇结束清理霸体"), Reaction->HasAttackArmor());
			if (bArmored)
			{
				if (Twin->GetCombatComponent()->HasActiveAction()) return false;
				Test->TestNull(TEXT("后摇结束回收提示"), Enemy->GetCombatVFXComponent()->DebugFindWindow(
					Scenario % 5 == 3 ? FName(TEXT("Armor.Heavy")) : FName(TEXT("Armor.Dash")), Serial));
			}
			HitObserver.Verify(*Test, FMath::RoundToInt(MaxFPS->GetFloat()));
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
	void CompareArmorPose()
	{
		const float Weight = Enemy->GetEnemyHitReactionComponent()->GetArmorHitWeight();
		const auto* Hit = Enemy->GetMesh();
		const auto* Reference = Twin->GetMesh();
		if (Phase == 3 && Weight <= 0.f) return;
		const auto* HitAnim = Hit->GetAnimInstance();
		const auto* RefAnim = Reference->GetAnimInstance();
		const double Difference = HitAnim->Montage_GetPosition(nullptr) - RefAnim->Montage_GetPosition(nullptr);
		MaxPoseDrift = FMath::Max(MaxPoseDrift, FMath::Abs(Difference));
		const auto Weapon = Hit->GetSocketTransform(TEXT("Weapon_r"), RTS_Component);
		const auto ReferenceWeapon = Reference->GetSocketTransform(TEXT("Weapon_r"), RTS_Component);
		for (const double Z : {-15., -135.})
		{
			const FVector Local(0., 0., Z);
			double& Worst = Phase == 2 ? MaxBaseError : MaxBladeError;
			Worst = FMath::Max(Worst, FVector::Dist(Weapon.TransformPosition(Local), ReferenceWeapon.TransformPosition(Local)));
		}
		if (Phase == 2)
		{
			++BasePoseSamples;
			return;
		}
		const FQuat Head = Hit->GetSocketTransform(TEXT("head"), RTS_Component).GetRotation();
		const FQuat OtherHead = Reference->GetSocketTransform(TEXT("head"), RTS_Component).GetRotation();
		MaxHeadAngle = FMath::Max(MaxHeadAngle, FMath::RadiansToDegrees(Head.AngularDistance(OtherHead)));
		++ArmorPoseSamples;
	}

	bool UpdateDefenseMatrix(double Now)
	{
		auto* Combat = Enemy->GetCombatComponent();
		auto* Anim = Enemy->GetMesh()->GetAnimInstance();
		auto* Defense = Hero->GetDefenseComponent();
		auto* Reaction = Enemy->GetEnemyHitReactionComponent();
		const bool bDodge = Scenario % 2 != 0;
		if (Phase == 0)
		{
			MaxFPS->SetWithCurrentPriority(Scenario / 10 == 0 ? 30.f : Scenario / 10 == 1 ? 60.f : 120.f);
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
			Anim->Montage_SetPosition(Montage, FirstPosition);
			Hero->SetActorLocation(FirstContact + FVector(0, 0, 550));
			Test->TestFalse(TEXT("高于整段刀刃的空中目标不能获奖"), Defense->QueryIncomingHits(.15f).bSucceeded);
			Hero->SetActorLocation(FirstContact);
			const FVector Delta = FirstContact - Enemy->GetActorLocation();
			Hero->SetActorRotation(Delta.GetSafeNormal2D().Rotation());
			Test->TestTrue(TEXT("背后来袭仍按刀刃接触判定"), Defense->QueryIncomingHits(.15f).bSucceeded);
			if (Delta.Size2D() > 50. && Data->Windows[0].Profile->bRequireLineOfSight)
			{
				auto* Wall = Enemy->GetWorld()->SpawnActor<AActor>();
				auto* Box = NewObject<UBoxComponent>(Wall);
				Wall->SetRootComponent(Box);
				Box->SetBoxExtent(FVector(5., 400., 400.));
				Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
				Box->SetCollisionResponseToAllChannels(ECR_Ignore);
				Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
				Box->RegisterComponent();
				// 墙靠近目标，给攻击者的根运动保留空间。
				Wall->SetActorLocationAndRotation(FirstContact - Delta.GetSafeNormal2D() * 25., Delta.GetSafeNormal2D().Rotation());
				Test->TestFalse(TEXT("有遮挡时刀刃不能穿墙贡献奖励"), Defense->QueryIncomingHits(.15f).bSucceeded);
				Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Wall->Destroy();
				++WallCases;
			}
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
			Phase = 2;
			if (bDodge) ReadyAt = Now + .45;
			else ReadyWorldTime = Enemy->GetWorld()->GetTimeSeconds() + .7;
			return false;
		}
		Test->TestFalse(TEXT("防御奖励没有遗留冻结"), Reaction->IsActionFrozen());
		Test->TestEqual(TEXT("防御奖励到期恢复飞雪时间"), Hero->CustomTimeDilation,1.f);
		Test->TestEqual(TEXT("防御奖励到期恢复敌人时间"), Enemy->CustomTimeDilation,1.f);
		Test->TestEqual(TEXT("防御奖励保留攻击 Serial"), Combat->GetCombatSnapshot().CurrentActionSerial,Serial);
		Enemy->GetADAbilitySystemComponent()->CancelAllAbilities();
		if (++Scenario == 30)
		{
			Test->AddInfo(FString::Printf(TEXT("Elite obstacle cases=%d"), WallCases));
			Test->TestTrue(TEXT("包含有效视线墙场景"), WallCases > 0);
			return true;
		}
		Phase = 0; ReadyAt = Now + .2; return false;
	}
	FEliteHitObserver HitObserver;
	TWeakObjectPtr<AADEnemyCharacter> Twin;
	bool bWaitedForResumeTick = false;
	int32 WallCases = 0;
	int32 ArmorPoseSamples = 0, BasePoseSamples = 0;
	double MaxHeadAngle = 0., MaxBladeError = 0., MaxPoseDrift = 0., MaxBaseError = 0.;
	TArray<double> FrameTimes[3];
	int32 CumulativeContacts[3] = {};
	double LastFrame = 0.;
	int32 ActiveSegment = INDEX_NONE;
	FAutomationTestBase* Test; bool bEndurance; bool bDefenseMatrix;
	TWeakObjectPtr<AADEnemyCharacter> Enemy; TWeakObjectPtr<AADPlayerCharacter> Hero;
	FVector Origin; double Deadline=0, ReadyAt=0, ReadyWorldTime=0, StartedAt=0, LastActionAt=0, FrozenClock=0;
	int32 Phase=0, Scenario=0, Serial=0, LastSerial=INDEX_NONE, StartedActions=0;
	float FrozenPosition=0, SlowPosition=0, OldFPS=0; IConsoleVariable* MaxFPS=nullptr; TSet<FGameplayTag> Actions;
};
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADEliteLifecyclePIETest, "ActionDemo.Enemy.Elite.PIE.Lifecycle", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FADEliteLifecyclePIETest::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/ActionDemo/Maps/DevelopMap_1")));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForEditorNavMeshBuildCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FADStartCombatPIECommand()); AddCommand(new FElitePIEScenario(this, false));
	AddCommand(new FADFinishPIECommand(this)); return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADEliteEndurancePIETest, "ActionDemo.Enemy.Elite.PIE.Endurance", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FADEliteEndurancePIETest::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/ActionDemo/Maps/DevelopMap_1")));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForEditorNavMeshBuildCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FADStartCombatPIECommand()); AddCommand(new FElitePIEScenario(this, true));
	AddCommand(new FADFinishPIECommand(this)); return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADEliteDefenseMatrixPIETest, "ActionDemo.Enemy.Elite.PIE.DefenseMatrix", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)
bool FADEliteDefenseMatrixPIETest::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/ActionDemo/Maps/DevelopMap_1")));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForEditorNavMeshBuildCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FADStartCombatPIECommand()); AddCommand(new FElitePIEScenario(this, false, true));
	AddCommand(new FADFinishPIECommand(this)); return true;
}
#endif
