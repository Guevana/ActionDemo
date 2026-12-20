#include "Game/ADPlayerController.h"

#include "Game/ADPlayerMovementMath.h"

#include "AbilitySystem/ADAbilitySystemComponent.h"
#include "AbilitySystem/Abilities/ADGameplayAbility.h"
#include "Character/Base/ADCharacterBase.h"
#include "Character/Data/ADCharacterDefinition.h"
#include "Character/Player/ADPlayerCharacter.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Components/Input/ADAbilityQueueComponent.h"
#include "Components/StateTreeComponent.h"
#include "Components/Target/ADTargetingComponent.h"
#include "Core/Tags/ADGameplayTags.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Input/Data/ADInputConfigData.h"
#include "InputAction.h"
#include "GameplayEffect.h"
#include "Camera/PlayerCameraManager.h"
#include "UI/ADCombatUIViewModel.h"
#include "UI/Widgets/ADCombatHUDWidget.h"

AADPlayerController::AADPlayerController()
{
	bReplicates = true;
}

void AADPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	BindConfiguredInputActions();
}

void AADPlayerController::BeginPlay()
{
	Super::BeginPlay();

	RefreshConfiguredInputConfiguration();
	InitializeCombatUI();
	RefreshCombatUIBinding();
}

void AADPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ReleaseConfiguredCombatInputs();
	ResetConfiguredInputMappings();
	ShutdownCombatUI();
	Super::EndPlay(EndPlayReason);
}

void AADPlayerController::SetPawn(APawn* InPawn)
{
	APawn* PreviousPawn = GetPawn();
	if (PreviousPawn != InPawn)
	{
		ReleaseConfiguredCombatInputs();
	}
	Super::SetPawn(InPawn);

	// 先解除旧角色输入，再按新 Definition 重建映射。
	if (PreviousPawn != InPawn)
	{
		SetFreeMovementMode();
	}

	RefreshConfiguredInputConfiguration();
	RefreshCombatUIBinding();
}

void AADPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	RefreshConfiguredInputConfiguration();
	RefreshCombatUIBinding();
}

void AADPlayerController::SetFreeMovementMode()
{
	PlayerMovementMode = EADPlayerMovementMode::Free;
	LockOnMovementModeParams = FADLockOnMovementModeParams();
}

void AADPlayerController::SetLockOnMovementMode(AActor* TargetActor, float MinTargetDistance, bool bAllowForwardMoveAtCloseRange)
{
	if (!IsValidLockOnMovementTarget(TargetActor))
	{
		SetFreeMovementMode();
		return;
	}

	PlayerMovementMode = EADPlayerMovementMode::LockOn;
	LockOnMovementModeParams.TargetActor = TargetActor;
	LockOnMovementModeParams.MinTargetDistance = FMath::Max(0.0f, MinTargetDistance);
	LockOnMovementModeParams.bAllowForwardMoveAtCloseRange = bAllowForwardMoveAtCloseRange;
}

EADPlayerMovementMode AADPlayerController::GetPlayerMovementMode() const
{
	return PlayerMovementMode;
}

void AADPlayerController::RefreshConfiguredInputConfiguration()
{
	BindConfiguredInputActions();
	RebindConfiguredCombatInputActions();
	ResetConfiguredInputMappings();
	InitializeConfiguredInputMappings();
}

void AADPlayerController::InitializeCombatUI()
{
	if ((!HasActorBegunPlay() && !IsActorBeginningPlay()) || !IsLocalController())
	{
		return;
	}

	if (CombatUIViewModel == nullptr)
	{
		CombatUIViewModel = NewObject<UADCombatUIViewModel>(this);
	}

	if (CombatHUDWidget == nullptr && CombatHUDWidgetClass != nullptr)
	{
		CombatHUDWidget = CreateWidget<UADCombatHUDWidget>(this, CombatHUDWidgetClass);
		if (CombatHUDWidget != nullptr)
		{
			CombatHUDWidget->SetViewModel(CombatUIViewModel);
			CombatHUDWidget->AddToPlayerScreen();
			RefreshCombatHUDVisibility();
		}
	}
}

void AADPlayerController::SetCombatHUDHiddenByCinematic(bool bShouldHide)
{
	if (bCombatHUDHiddenByCinematic == bShouldHide)
	{
		return;
	}

	if (bShouldHide && CombatHUDWidget != nullptr)
	{
		PreCinematicHUDVisibility = CombatHUDWidget->GetVisibility();
		bHasSavedPreCinematicHUDVisibility = true;
	}
	bCombatHUDHiddenByCinematic = bShouldHide;
	RefreshCombatHUDVisibility();
}

void AADPlayerController::RefreshCombatHUDVisibility()
{
	if (CombatHUDWidget == nullptr)
	{
		return;
	}
	if (bCombatHUDHiddenByCinematic || !CombatUIViewModel || !CombatUIViewModel->HasSnapshot())
	{
		CombatHUDWidget->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	CombatHUDWidget->SetVisibility(
		bHasSavedPreCinematicHUDVisibility ? PreCinematicHUDVisibility : ESlateVisibility::Visible);
	bHasSavedPreCinematicHUDVisibility = false;
}

void AADPlayerController::RefreshCombatUIBinding()
{
	InitializeCombatUI();
	if (CombatUIViewModel == nullptr)
	{
		return;
	}

	AADPlayerCharacter* PlayerCharacter = GetControlledPlayerCharacter();
	if (PlayerCharacter == nullptr || CombatUIConfig == nullptr || !PlayerCharacter->IsCharacterDefinitionAssembled())
	{
		CombatUIViewModel->Unbind();
		RefreshCombatHUDVisibility();
		return;
	}

	CombatUIViewModel->BindToCharacter(this, PlayerCharacter, CombatUIConfig);
	RefreshCombatHUDVisibility();
}

void AADPlayerController::ShutdownCombatUI()
{
	bCombatHUDHiddenByCinematic = false;
	bHasSavedPreCinematicHUDVisibility = false;
	if (CombatUIViewModel != nullptr)
	{
		CombatUIViewModel->Unbind();
	}
	if (CombatHUDWidget != nullptr)
	{
		CombatHUDWidget->RemoveFromParent();
		CombatHUDWidget->SetViewModel(nullptr);
	}
	CombatHUDWidget = nullptr;
	CombatUIViewModel = nullptr;
}

void AADPlayerController::BindConfiguredInputActions()
{
	UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(InputComponent);
	if (bInputActionsBound || EnhancedInputComponent == nullptr)
	{
		return;
	}

	if (MoveInputAction != nullptr)
	{
		EnhancedInputComponent->BindAction(
			MoveInputAction.Get(),
			MoveTriggerEvent,
			this,
			GET_FUNCTION_NAME_CHECKED(AADPlayerController, Ability_HandleMoveInput));
	}

	if (LookInputAction != nullptr)
	{
		EnhancedInputComponent->BindAction(
			LookInputAction.Get(),
			LookTriggerEvent,
			this,
			GET_FUNCTION_NAME_CHECKED(AADPlayerController, Ability_HandleLookInput));
	}

	if (SwitchTargetInputAction)
	{
		EnhancedInputComponent->BindAction(SwitchTargetInputAction.Get(), ETriggerEvent::Started,
			this, &AADPlayerController::HandleSwitchTargetInput);
	}

	bInputActionsBound = true;
}

void AADPlayerController::RebindConfiguredCombatInputActions()
{
	UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(InputComponent);
	if (EnhancedInputComponent == nullptr)
	{
		return;
	}

	for (const uint32 BindingHandle : ConfiguredCombatInputBindingHandles)
	{
		EnhancedInputComponent->RemoveBindingByHandle(BindingHandle);
	}
	ConfiguredCombatInputBindingHandles.Reset();

	const UADInputConfigData* ResolvedInputConfig = GetResolvedInputConfig();
	if (ResolvedInputConfig == nullptr)
	{
		return;
	}

	for (const FADAbilityInputBinding& Binding : ResolvedInputConfig->AbilityInputBindings)
	{
		if (Binding.InputAction == nullptr || !Binding.InputTag.IsValid())
		{
			continue;
		}

		// Started 只记录按压事实，不代表 Hold/Tap 等触发条件已经满足。
		if (Binding.bTrackHeldInput && Binding.TriggerEvent != ETriggerEvent::Started)
		{
			const auto& StartedBinding = EnhancedInputComponent->BindAction(Binding.InputAction.Get(), ETriggerEvent::Started,
				this, GET_FUNCTION_NAME_CHECKED(AADPlayerController, Ability_HandleConfiguredCombatInputStarted));
			ConfiguredCombatInputBindingHandles.Add(StartedBinding.GetHandle());
		}
		const FEnhancedInputActionEventBinding& InputBinding = EnhancedInputComponent->BindAction(
			Binding.InputAction.Get(),
			Binding.TriggerEvent,
			this,
			GET_FUNCTION_NAME_CHECKED(AADPlayerController, Ability_HandleConfiguredCombatInput));
		ConfiguredCombatInputBindingHandles.Add(InputBinding.GetHandle());

		// 按住式动作（如疾跑）额外绑定松开事件，取消由该 InputTag 激活的 Ability。
		if (Binding.bCancelAbilityOnRelease || Binding.bTrackHeldInput)
		{
			const FEnhancedInputActionEventBinding& ReleaseBinding = EnhancedInputComponent->BindAction(
				Binding.InputAction.Get(),
				ETriggerEvent::Completed,
				this,
				GET_FUNCTION_NAME_CHECKED(AADPlayerController, Ability_HandleConfiguredCombatInputReleased));
			ConfiguredCombatInputBindingHandles.Add(ReleaseBinding.GetHandle());
   const auto& CancelBinding = EnhancedInputComponent->BindAction(Binding.InputAction.Get(), ETriggerEvent::Canceled,
    this, GET_FUNCTION_NAME_CHECKED(AADPlayerController, Ability_HandleConfiguredCombatInputCanceled));
   ConfiguredCombatInputBindingHandles.Add(CancelBinding.GetHandle());

		}
	}
}

void AADPlayerController::Ability_HandleConfiguredCombatInput(
	FInputActionValue ActionValue,
	float ElapsedTime,
	float TriggeredTime,
	const UInputAction* SourceAction)
{
	if (SourceAction == nullptr)
	{
		return;
	}

	const FADAbilityInputBinding* Binding = FindInputBindingByAction(SourceAction);
	AADPlayerCharacter* PlayerCharacter = GetControlledPlayerCharacter();
	if (Binding == nullptr || !Binding->InputTag.IsValid() || PlayerCharacter == nullptr || PlayerCharacter->IsDead())
	{
		return;
	}

	if (Binding->bTrackHeldInput)
	{
		auto* Queue = PlayerCharacter->GetAbilityQueueComponent();
		if (Binding->TriggerEvent == ETriggerEvent::Started) Queue->PressInput(Binding->InputTag);
		if (!Queue->TryDispatchHeldInput(Binding->InputTag)) return;
	}
	bool bAccepted = false;

	switch (Binding->DispatchMode)
	{
	case EADInputDispatchMode::BufferedStateTree:
		if (UADAbilityQueueComponent* Queue = PlayerCharacter->GetAbilityQueueComponent())
		{
			// 返回值带 Revision：UI 需要它把后续的消费/过期与本次按压对上。
			const FADBufferedInputSnapshot Snapshot = Queue->BufferInputTag(
				Binding->InputTag,
				Binding->bHighPriorityCancelInput);
			bAccepted = Snapshot.IsValid();
		}

		if (UStateTreeComponent* CombatStateTreeComponent = PlayerCharacter->GetCombatStateTreeComponent())
		{
			if (CombatStateTreeComponent->IsRunning())
			{
				CombatStateTreeComponent->SendStateTreeEvent(Binding->InputTag);
			}
		}
		break;

	case EADInputDispatchMode::DirectAbility:
	default:
		if (UADAbilitySystemComponent* AbilitySystem = PlayerCharacter->GetADAbilitySystemComponent())
		{
			bAccepted = AbilitySystem->TryActivateAbilityByInputTag(
				Binding->InputTag,
				Binding->bHighPriorityCancelInput);
		}
		break;
	}

	// 在分发之后广播：UI 只观察意图，不参与分发决策。被早退守卫拦下的输入不广播，
	// 否则死亡或按住不放时会逐帧刷出无效反馈。
	OnCombatInputObserved.Broadcast(Binding->InputTag, Binding->DispatchMode, bAccepted);
}

void AADPlayerController::Ability_HandleConfiguredCombatInputStarted(FInputActionValue ActionValue, float ElapsedTime, float TriggeredTime, const UInputAction* SourceAction)
{
	const auto* Binding = FindInputBindingByAction(SourceAction);
	auto* ControlledCharacter = GetControlledPlayerCharacter();
	if (Binding && Binding->bTrackHeldInput && ControlledCharacter && !ControlledCharacter->IsDead())
		ControlledCharacter->GetAbilityQueueComponent()->PressInput(Binding->InputTag);
}

void AADPlayerController::Ability_HandleConfiguredCombatInputReleased(
	FInputActionValue ActionValue,
	float ElapsedTime,
	float TriggeredTime,
	const UInputAction* SourceAction)
{
	if (SourceAction == nullptr)
	{
		return;
	}

	const FADAbilityInputBinding* Binding = FindInputBindingByAction(SourceAction);
	AADPlayerCharacter* PlayerCharacter = GetControlledPlayerCharacter();
	if (Binding == nullptr || (!Binding->bCancelAbilityOnRelease && !Binding->bTrackHeldInput) || !Binding->InputTag.IsValid()
		|| PlayerCharacter == nullptr || PlayerCharacter->IsDead())
	{
		return;
	}

	if (Binding->bTrackHeldInput) PlayerCharacter->GetAbilityQueueComponent()->ReleaseInput(Binding->InputTag, false);
	if (!Binding->bCancelAbilityOnRelease) return;
	if (UADAbilitySystemComponent* AbilitySystemComponent = PlayerCharacter->GetADAbilitySystemComponent())
	{
		AbilitySystemComponent->CancelAbilityByInputTag(Binding->InputTag);
	}
}

bool AADPlayerController::TryResendBufferedStateTreeInput()
{
	AADPlayerCharacter* PlayerCharacter = GetControlledPlayerCharacter();
	if (PlayerCharacter == nullptr)
	{
		return false;
	}

	UADAbilityQueueComponent* QueueComponent = PlayerCharacter->GetAbilityQueueComponent();
	UStateTreeComponent* CombatStateTreeComponent = PlayerCharacter->GetCombatStateTreeComponent();
	if (QueueComponent == nullptr || CombatStateTreeComponent == nullptr || !CombatStateTreeComponent->IsRunning())
	{
		return false;
	}

	FADBufferedInputSnapshot Snapshot;
	if (QueueComponent->PeekFreshBufferedInput(Snapshot))
	{
		CombatStateTreeComponent->SendStateTreeEvent(Snapshot.InputTag);
		return true;
	}

	return false;
}

void AADPlayerController::Ability_HandleMoveInput(
	FInputActionValue ActionValue, 
	float ElapsedTime, 
	float TriggeredTime,
	const UInputAction* SourceAction)
{
	AADPlayerCharacter* PlayerCharacter = GetControlledPlayerCharacter();
	if (PlayerCharacter == nullptr)
	{
		return;
	}

	const FVector2D MovementInput = ActionValue.Get<FVector2D>();
	if (MovementInput.IsNearlyZero())
	{
		return;
	}

	if (UADCombatComponent* CombatComponent = PlayerCharacter->GetCombatComponent())
	{
		CombatComponent->StopResidualActionMontage();
	}

	const UADAbilitySystemComponent* AbilitySystemComponent = PlayerCharacter->GetADAbilitySystemComponent();
	const bool bIsSprinting = AbilitySystemComponent != nullptr
		&& AbilitySystemComponent->HasMatchingGameplayTag(ADGameplayTags::State_Sprint);
	if (bIsSprinting)
	{
		// Sprint 始终以 GCS 最终输出镜头建立前/右轴，不使用可能已与画面分离的 ControlRotation。
		HandleOutputCameraRelativeMoveInput(PlayerCharacter, MovementInput);
		return;
	}

	if (FADPlayerMovementMath::ShouldUseLockOnWalkControl(
		PlayerMovementMode == EADPlayerMovementMode::LockOn,
		bIsSprinting))
	{
		if (TryHandleLockOnMoveInput(PlayerCharacter, MovementInput))
		{
			return;
		}
	}

	// Sprint 只绕过锁定输入映射；锁定目标、角色朝向与 Camera Rig 生命周期保持不变。
	HandleFreeMoveInput(PlayerCharacter, MovementInput);
}

void AADPlayerController::HandleFreeMoveInput(AADPlayerCharacter* PlayerCharacter, const FVector2D& MovementInput)
{
	if (PlayerCharacter == nullptr)
	{
		return;
	}

	const FRotator CurrentControlRotation = GetControlRotation();
	const FRotator YawRotation(0.0f, CurrentControlRotation.Yaw, 0.0f);
	const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
	const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

	PlayerCharacter->AddMovementInput(ForwardDirection, MovementInput.Y);
	PlayerCharacter->AddMovementInput(RightDirection, MovementInput.X);
}

void AADPlayerController::HandleOutputCameraRelativeMoveInput(
	AADPlayerCharacter* PlayerCharacter,
	const FVector2D& MovementInput)
{
	ApplyWorldMovementInput(PlayerCharacter, BuildOutputCameraRelativeWorldInput(MovementInput));
}

FVector AADPlayerController::BuildOutputCameraRelativeWorldInput(const FVector2D& MovementInput) const
{
	const FRotator CameraRotation = IsValid(PlayerCameraManager)
		? PlayerCameraManager->GetCameraRotation()
		: GetControlRotation();
	return FADPlayerMovementMath::BuildCameraRelativeWorldInput(MovementInput, CameraRotation.Yaw);
}

void AADPlayerController::ApplyWorldMovementInput(AADPlayerCharacter* PlayerCharacter, const FVector& WorldInput)
{
	if (PlayerCharacter == nullptr)
	{
		return;
	}

	const double InputMagnitude = WorldInput.Size();
	if (InputMagnitude > UE_DOUBLE_SMALL_NUMBER)
	{
		PlayerCharacter->AddMovementInput(WorldInput / InputMagnitude, InputMagnitude);
	}
}

bool AADPlayerController::TryHandleLockOnMoveInput(AADPlayerCharacter* PlayerCharacter, const FVector2D& MovementInput)
{
	if (PlayerCharacter == nullptr)
	{
		return false;
	}

	AActor* TargetActor = LockOnMovementModeParams.TargetActor;
	if (!IsValidLockOnMovementTarget(TargetActor))
	{
		SetFreeMovementMode();
		return false;
	}

	// 锁敌移动以玩家当前实际看到的镜头为准；动作 Rig 改变视角时输入坐标也同步变化。
	FVector WorldInput = BuildOutputCameraRelativeWorldInput(MovementInput);
	WorldInput = FADPlayerMovementMath::ConstrainCloseRangeMove(
		WorldInput,
		PlayerCharacter->GetActorLocation(),
		TargetActor->GetActorLocation(),
		LockOnMovementModeParams.MinTargetDistance,
		LockOnMovementModeParams.bAllowForwardMoveAtCloseRange);

	ApplyWorldMovementInput(PlayerCharacter, WorldInput);
	return true;
}

bool AADPlayerController::IsValidLockOnMovementTarget(const AActor* TargetActor) const
{
	return AADCharacterBase::IsAliveCombatTarget(TargetActor, GetPawn());
}

void AADPlayerController::HandleSwitchTargetInput(const FInputActionValue& ActionValue)
{
	const AADPlayerCharacter* PlayerCharacter = GetControlledPlayerCharacter();
	if (!PlayerCharacter || PlayerCharacter->IsDead() || IsMoveInputIgnored() || ActionValue.GetValueType() != EInputActionValueType::Axis1D)
	{
		return;
	}

	// 锁定的开始和结束归 GA 所有。换目标只更新视角事实，不修改攻击时冻结的目标。
	UADTargetingComponent* Targeting = PlayerCharacter->GetTargetingComponent();
	const float Direction = ActionValue.Get<float>();
	if (Targeting && Targeting->HasCurrentTarget() && !FMath::IsNearlyZero(Direction))
	{
		Targeting->SwitchTarget(Direction > 0.f ? 1 : -1);
	}
}

void AADPlayerController::Ability_HandleLookInput(FInputActionValue ActionValue,
	float ElapsedTime,
	float TriggeredTime,
	const UInputAction* SourceAction)
{
	AADPlayerCharacter* PlayerCharacter = GetControlledPlayerCharacter();
	if (PlayerCharacter == nullptr)
	{
		return;
	}

	// 锁敌、Camera Frame 与 Sequence 各自管理锁定原因，输入层只读取合并结果。
	if (PlayerCharacter->IsLookInputLocked())
	{
		return;
	}

	const FVector2D LookInput = ActionValue.Get<FVector2D>();
	AddYawInput(LookInput.X);
	AddPitchInput(LookInput.Y);
}

void AADPlayerController::InitializeConfiguredInputMappings()
{
	UADInputConfigData* ResolvedInputConfig = GetResolvedInputConfig();
	if (bInputMappingsInitialized || ResolvedInputConfig == nullptr)
	{
		return;
	}

	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	if (LocalPlayer == nullptr)
	{
		return;
	}

	UEnhancedInputLocalPlayerSubsystem* InputSubsystem = LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>();
	if (InputSubsystem == nullptr)
	{
		return;
	}

	for (const FADInputMappingContextEntry& Entry : ResolvedInputConfig->MappingContexts)
	{
		if (Entry.MappingContext != nullptr)
		{
			InputSubsystem->AddMappingContext(Entry.MappingContext, Entry.Priority);
			AppliedInputMappingContexts.Add(Entry.MappingContext);
		}
	}

	bInputMappingsInitialized = true;
}

void AADPlayerController::ResetConfiguredInputMappings()
{
	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	UEnhancedInputLocalPlayerSubsystem* InputSubsystem = LocalPlayer != nullptr
		? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>()
		: nullptr;
	if (InputSubsystem != nullptr)
	{
		for (const UInputMappingContext* MappingContext : AppliedInputMappingContexts)
		{
			if (MappingContext != nullptr)
			{
				InputSubsystem->RemoveMappingContext(MappingContext);
			}
		}
	}

	AppliedInputMappingContexts.Reset();
	bInputMappingsInitialized = false;
}

UADInputConfigData* AADPlayerController::GetResolvedInputConfig() const
{
	if (const AADPlayerCharacter* PlayerCharacter = GetControlledPlayerCharacter())
	{
		if (const UADCharacterDefinition* Definition = PlayerCharacter->GetCharacterDefinition())
		{
			return Definition->InputConfig;
		}
	}

	return nullptr;
}

const FADAbilityInputBinding* AADPlayerController::FindInputBindingByAction(const UInputAction* InputAction) const
{
	UADInputConfigData* ResolvedInputConfig = GetResolvedInputConfig();
	if (ResolvedInputConfig == nullptr || InputAction == nullptr)
	{
		return nullptr;
	}

	for (const FADAbilityInputBinding& Binding : ResolvedInputConfig->AbilityInputBindings)
	{
		if (Binding.InputAction == InputAction)
		{
			return &Binding;
		}
	}

	return nullptr;
}

AADPlayerCharacter* AADPlayerController::GetControlledPlayerCharacter() const
{
	return Cast<AADPlayerCharacter>(GetPawn());
}

void AADPlayerController::Ability_HandleConfiguredCombatInputCanceled(FInputActionValue ActionValue, float ElapsedTime, float TriggeredTime, const UInputAction* SourceAction)
{
	const auto* Binding = FindInputBindingByAction(SourceAction);
	auto* ControlledCharacter = GetControlledPlayerCharacter();
	if (!Binding || !ControlledCharacter)
	{
		return;
	}

	if (Binding->bTrackHeldInput)
	{
		ControlledCharacter->GetAbilityQueueComponent()->ReleaseInput(Binding->InputTag, true);
	}
	if (Binding->bCancelAbilityOnRelease)
	{
		ControlledCharacter->GetADAbilitySystemComponent()->CancelAbilityByInputTag(Binding->InputTag);
	}
}

void AADPlayerController::ReleaseConfiguredCombatInputs()
{
	AADPlayerCharacter* ControlledCharacter = GetControlledPlayerCharacter();
	if (!ControlledCharacter)
	{
		return;
	}
	if (auto* Queue = ControlledCharacter->GetAbilityQueueComponent())
	{
		Queue->ClearBufferedInput();
		Queue->ClearHeldInputs();
	}

	// 疾跑等 DirectAbility 不一定经过 HeldInputs。失焦、换 Pawn 时可能收不到 Completed。
	auto* ASC = ControlledCharacter->GetADAbilitySystemComponent();
	const auto* Config = GetResolvedInputConfig();
	if (ASC && Config)
	{
		for (const FADAbilityInputBinding& Binding : Config->AbilityInputBindings)
		{
			if (Binding.bCancelAbilityOnRelease)
			{
				ASC->CancelAbilityByInputTag(Binding.InputTag);
			}
		}
	}
}

void AADPlayerController::FlushPressedKeys()
{
	ReleaseConfiguredCombatInputs();
	Super::FlushPressedKeys();
}
