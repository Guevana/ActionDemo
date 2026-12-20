#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Tests/ADCombatPIECommands.h"
#include "Components/BoxComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "EngineUtils.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "InputMappingContext.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "UObject/UnrealType.h"

namespace
{
	// 只在独立演示关卡中访问第三方蓝图。主项目不引用其角色或输入资产。
	class FADNiagaraDemoCommand final : public IAutomationLatentCommand
	{
	public:
		explicit FADNiagaraDemoCommand(FAutomationTestBase* InTest) : Test(InTest) {}

		bool Update() override
		{
			const double RealTime = FPlatformTime::Seconds();
			if (Deadline == 0.) Deadline = RealTime + 180.;
			if (RealTime >= Deadline)
			{
				Test->AddError(FString::Printf(TEXT("演示交互超时，已完成 %d 个触发区"), Index));
				return true;
			}
			UWorld* World = GEditor->PlayWorld;
			if (!World || !World->HasBegunPlay() || World->GetTimeSeconds() < Next) return false;
			auto* Controller = World->GetFirstPlayerController();
			auto* Character = Controller ? Controller->GetCharacter() : nullptr;
			if (!Character || !Controller->GetLocalPlayer() || !World->GetGameViewport()) return false;
			auto* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Controller->GetLocalPlayer());
			if (!Test->TestNotNull(TEXT("演示关卡有本地增强输入"), Input)) return true;

			const double Now = World->GetTimeSeconds();
			const auto SendKey = [&](FKey Key, bool bPressed)
			{
				Controller->InputKey(FInputKeyEventArgs(World->GetGameViewport()->Viewport, FInputDeviceId::CreateFromInternalId(0),
					Key, bPressed ? IE_Pressed : IE_Released, bPressed ? 1.f : 0.f, false, FPlatformTime::Cycles64()));
			};
			const FKey TriggerKey = Index % 2 == 0 ? EKeys::E : EKeys::V;
			switch (Phase)
			{
			case EPhase::Start:
			{
				Context = LoadObject<UInputMappingContext>(nullptr, TEXT("/Game/NiagaraMagicalSlashes/Demo/ThirdPersonBP/Input/IMC_Demo"));
				if (!Test->TestTrue(TEXT("演示角色独立安装输入映射"), Context.IsValid() && Input->HasMappingContext(Context.Get()))
					|| !Test->TestEqual(TEXT("演示地图使用配套角色"), Character->GetClass()->GetFName(), FName(TEXT("ThirdPersonCharacter_C")))) return true;
				int32 Displays = 0;
				for (TActorIterator<AActor> It(World); It; ++It)
				{
					if (It->GetClass()->GetFName() == TEXT("BP_Key_C")) Keys.Add(*It);
					if (It->GetClass()->GetFName() == TEXT("BP_DemoDisplay_C")) ++Displays;
				}
				Test->TestEqual(TEXT("演示台保留完整"), Displays, 29);
				if (!Test->TestEqual(TEXT("可交互区域保留完整"), Keys.Num(), 24)) return true;
				Start = Character->GetActorLocation();
				ADCaptureCombatFrame(TEXT("DemoRecovered.png"));
				SendKey(EKeys::W, true);
				Next = Now + .5;
				Phase = EPhase::Walk;
				break;
			}
			case EPhase::Walk:
				SendKey(EKeys::W, false);
				Test->TestTrue(TEXT("W 驱动演示角色移动"), FVector::Dist2D(Start, Character->GetActorLocation()) > 15.);
				Start = Character->GetActorLocation();
				SendKey(EKeys::SpaceBar, true);
				Next = Now + .25;
				Phase = EPhase::Jump;
				break;
			case EPhase::Jump:
				SendKey(EKeys::SpaceBar, false);
				Test->TestTrue(TEXT("空格使角色离地"), Character->GetActorLocation().Z > Start.Z + 10.);
				Next = Now + 1.5;
				Phase = EPhase::Enter;
				break;
			case EPhase::Enter:
			{
				AActor* Key = Keys[Index].Get();
				if (!Test->TestNotNull(TEXT("演示实例仍有效"), Key)) return true;
				Trigger = Key->FindComponentByClass<UBoxComponent>();
				const auto* Property = FindFProperty<FObjectPropertyBase>(Key->GetClass(), TEXT("Niagara"));
				Effect = Property ? Cast<UNiagaraSystem>(Property->GetObjectPropertyValue_InContainer(Key)) : nullptr;
				if (!Test->TestNotNull(TEXT("交互区触发盒"), Trigger.Get()) || !Test->TestNotNull(TEXT("交互区特效"), Effect.Get())) return true;
				// BP_Key 在 Sphere 的世界位置叠加实例的 Location，避免把其他展示台的同名系统当成响应。
				const auto* Sphere = Key->FindComponentByClass<USphereComponent>();
				const auto* Offset = FindFProperty<FStructProperty>(Key->GetClass(), TEXT("Location"));
				if (!Test->TestNotNull(TEXT("特效位置锚点"), Sphere)
					|| !Test->TestTrue(TEXT("交互区位置偏移"), Offset && Offset->Struct == TBaseStructure<FVector>::Get())) return true;
				SpawnPosition = Sphere->GetComponentLocation() + *Offset->ContainerPtrToValuePtr<FVector>(Key);
				Character->SetActorLocation(Trigger->GetComponentLocation() + FVector(0, 0, 45), false, nullptr, ETeleportType::TeleportPhysics);
				Next = Now + .3;
				Phase = EPhase::Press;
				break;
			}
			case EPhase::Press:
				if (!Test->TestTrue(TEXT("按键前角色已进入触发区"), Trigger.IsValid() && Trigger->IsOverlappingActor(Character))) return true;
				// 演示台会独立播放同类效果。排除按键前已经活跃的实例，防止误判成功。
				Before.Reset();
				ForEachEffect(World, [&](UNiagaraComponent* Component) { Before.Add(Component); });
				SendKey(TriggerKey, true);
				EffectDeadline = Now + 2.5;
				Phase = EPhase::Observe;
				break;
			case EPhase::Observe:
			{
				bool bSpawned = false;
				ForEachEffect(World, [&](UNiagaraComponent* Component) { bSpawned |= !Before.Contains(Component); });
				if (!bSpawned && Now < EffectDeadline) return false;
				SendKey(TriggerKey, false);
				const FString Sample = FString::Printf(TEXT("%s %s %s"), *GetNameSafe(Keys[Index].Get()),
					*TriggerKey.ToString(), *GetNameSafe(Effect.Get()));
				Test->TestTrue(TEXT("按键触发新特效 ") + Sample, bSpawned);
				if (bSpawned) Test->AddInfo(TEXT("Demo effect ") + Sample);
				if (++Index < Keys.Num())
				{
					Next = Now + .1;
					Phase = EPhase::Enter;
					break;
				}
				Controller->UnPossess();
				Test->TestFalse(TEXT("解除占有移除演示映射"), Input->HasMappingContext(Context.Get()));
				Controller->Possess(Character);
				Test->TestTrue(TEXT("重新占有恢复演示映射"), Context.IsValid() && Input->HasMappingContext(Context.Get()));
				return true;
			}
			}
			return false;
		}

	private:
		void ForEachEffect(UWorld* World, TFunctionRef<void(UNiagaraComponent*)> Visit) const
		{
			for (TObjectIterator<UNiagaraComponent> It; It; ++It)
			{
				if (It->GetWorld() == World && It->GetAsset() == Effect.Get() && It->IsActive()
					&& It->GetComponentLocation().Equals(SpawnPosition, 1.))
				{
					Visit(*It);
				}
			}
		}

		enum class EPhase : uint8 { Start, Walk, Jump, Enter, Press, Observe };
		EPhase Phase = EPhase::Start;
		FAutomationTestBase* Test;
		double Next = 1.;
		double Deadline = 0.;
		double EffectDeadline = 0.;
		int32 Index = 0;
		FVector Start = FVector::ZeroVector;
		FVector SpawnPosition = FVector::ZeroVector;
		TWeakObjectPtr<UInputMappingContext> Context;
		TArray<TWeakObjectPtr<AActor>> Keys;
		TWeakObjectPtr<UBoxComponent> Trigger;
		TWeakObjectPtr<UNiagaraSystem> Effect;
		TSet<TWeakObjectPtr<UNiagaraComponent>> Before;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADNiagaraDemoTest, "ActionDemo.Validation.PIE.NiagaraDemo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)

bool FADNiagaraDemoTest::RunTest(const FString& Parameters)
{
	AddCommand(new FEditorLoadMap(TEXT("/Game/NiagaraMagicalSlashes/Map/Demo")));
	AddCommand(new FADStartCombatPIECommand());
	AddCommand(new FADNiagaraDemoCommand(this));
	AddCommand(new FADFinishPIECommand(this));
	return true;
}
#endif
