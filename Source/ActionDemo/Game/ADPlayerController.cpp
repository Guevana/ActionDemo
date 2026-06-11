#include "Game/ADPlayerController.h"

#include "AbilitySystem/ADAbilitySystemComponent.h"
#include "AbilitySystem/Abilities/ADGameplayAbility.h"
#include "Character/Base/ADCharacterBase.h"
#include "Character/Player/ADPlayerCharacter.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Components/Input/ADAbilityQueueComponent.h"
#include "Components/StateTreeComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Input/Data/ADInputConfigData.h"
#include "InputAction.h"
#include "Math/RotationMatrix.h"
#include "GameplayEffect.h"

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

	BindConfiguredInputActions();
	InitializeConfiguredInputMappings();
	GrantStartupAbilitiesFromConfig();
}

void AADPlayerController::SetPawn(APawn* InPawn)
{
	APawn* PreviousPawn = GetPawn();
	Super::SetPawn(InPawn);

	if (PreviousPawn != InPawn)
	{
		SetFreeMovementMode();
		bStartupAbilitiesGranted = false;

		if (InputConfig == nullptr)
		{
			bInputActionsBound = false;
			bInputMappingsInitialized = false;
		}
	}

	BindConfiguredInputActions();
	InitializeConfiguredInputMappings();
}

void AADPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	bStartupAbilitiesGranted = false;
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

	UADInputConfigData* ResolvedInputConfig = GetResolvedInputConfig();
	if (ResolvedInputConfig != nullptr)
	{
		for (const FADAbilityInputBinding& Binding : ResolvedInputConfig->AbilityInputBindings)
		{
			if (Binding.InputAction == nullptr || !Binding.InputTag.IsValid())
			{
				continue;
			}

			EnhancedInputComponent->BindAction(
				Binding.InputAction.Get(),
				Binding.TriggerEvent,
				this,
				GET_FUNCTION_NAME_CHECKED(AADPlayerController, Ability_HandleConfiguredCombatInput));
		}
	}

	bInputActionsBound = true;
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
	if (Binding == nullptr || !Binding->InputTag.IsValid() || PlayerCharacter == nullptr)
	{
		return;
	}

	switch (Binding->DispatchMode)
	{
	case EADInputDispatchMode::BufferedStateTree:
		if (PlayerCharacter->GetAbilityQueueComponent() != nullptr)
		{
			PlayerCharacter->GetAbilityQueueComponent()->BufferInputTag(Binding->InputTag);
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
		if (PlayerCharacter->GetADAbilitySystemComponent() != nullptr)
		{
			PlayerCharacter->GetADAbilitySystemComponent()->TryActivateAbilityByInputTag(Binding->InputTag);
		}
		break;
	}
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

	switch (PlayerMovementMode)
	{
	case EADPlayerMovementMode::LockOn:
		if (TryHandleLockOnMoveInput(PlayerCharacter, MovementInput))
		{
			return;
		}
		break;

	case EADPlayerMovementMode::Free:
	default:
		break;
	}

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

	FVector ToTarget = TargetActor->GetActorLocation() - PlayerCharacter->GetActorLocation();
	ToTarget.Z = 0.0f;

	if (ToTarget.IsNearlyZero())
	{
		return true;
	}

	const float TargetDistance = ToTarget.Size();
	const FVector ForwardToTarget = ToTarget / TargetDistance;
	const FVector RightAroundTarget = FVector::CrossProduct(FVector::UpVector, ForwardToTarget).GetSafeNormal();
	const bool bIsForwardInput = MovementInput.Y > 0.0f;
	const bool bCanMoveForward = !bIsForwardInput ||
		LockOnMovementModeParams.bAllowForwardMoveAtCloseRange ||
		TargetDistance > LockOnMovementModeParams.MinTargetDistance;

	if (bCanMoveForward)
	{
		PlayerCharacter->AddMovementInput(ForwardToTarget, MovementInput.Y);
	}

	PlayerCharacter->AddMovementInput(RightAroundTarget, MovementInput.X);
	return true;
}

bool AADPlayerController::IsValidLockOnMovementTarget(const AActor* TargetActor) const
{
	const AADCharacterBase* TargetCharacter = Cast<AADCharacterBase>(TargetActor);
	return IsValid(TargetActor) && TargetActor != GetPawn() && TargetCharacter != nullptr && !TargetCharacter->IsDead();
}

void AADPlayerController::Ability_HandleLookInput(FInputActionValue ActionValue, 
	float ElapsedTime,
	float TriggeredTime,
	const UInputAction* SourceAction)
{	AADPlayerCharacter* PlayerCharacter = GetControlledPlayerCharacter();
	if (PlayerCharacter == nullptr)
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
		}
	}

	bInputMappingsInitialized = true;
}

void AADPlayerController::GrantStartupAbilitiesFromConfig()
{
	AADPlayerCharacter* PlayerCharacter = GetControlledPlayerCharacter();
	UADInputConfigData* ResolvedInputConfig = GetResolvedInputConfig();
	if (bStartupAbilitiesGranted || !HasAuthority() || ResolvedInputConfig == nullptr || PlayerCharacter == nullptr || PlayerCharacter->GetADAbilitySystemComponent() == nullptr)
	{
		return;
	}

	ApplyStartupAttributeEffectsFromConfig(PlayerCharacter, ResolvedInputConfig);

	for (const TSubclassOf<UADGameplayAbility>& AbilityClass : ResolvedInputConfig->StartupAbilities)
	{
		if (!AbilityClass)
		{
			continue;
		}

		FGameplayAbilitySpec AbilitySpec(AbilityClass, 1, INDEX_NONE, this);
		PlayerCharacter->GetADAbilitySystemComponent()->GiveAbility(AbilitySpec);
	}

	bStartupAbilitiesGranted = true;
}

void AADPlayerController::ApplyStartupAttributeEffectsFromConfig(AADPlayerCharacter* PlayerCharacter, const UADInputConfigData* ResolvedInputConfig)
{
	if (PlayerCharacter == nullptr || ResolvedInputConfig == nullptr || PlayerCharacter->GetADAbilitySystemComponent() == nullptr)
	{
		return;
	}

	UADAbilitySystemComponent* ASC = PlayerCharacter->GetADAbilitySystemComponent();
	for (const TSubclassOf<UGameplayEffect>& EffectClass : ResolvedInputConfig->StartupAttributeEffects)
	{
		if (EffectClass == nullptr)
		{
			continue;
		}

		FGameplayEffectContextHandle EffectContext = ASC->MakeEffectContext();
		EffectContext.AddSourceObject(this);
		FGameplayEffectSpecHandle SpecHandle = ASC->MakeOutgoingSpec(EffectClass, 1.0f, EffectContext);
		if (SpecHandle.IsValid() && SpecHandle.Data.IsValid())
		{
			ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
		}
	}
}

UADInputConfigData* AADPlayerController::GetResolvedInputConfig() const
{
	if (InputConfig != nullptr)
	{
		return InputConfig;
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
