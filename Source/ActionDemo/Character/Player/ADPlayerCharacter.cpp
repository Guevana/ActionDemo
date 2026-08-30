#include "Character/Player/ADPlayerCharacter.h"

#include "AbilitySystem/ADAbilitySystemComponent.h"
#include "AbilitySystem/Attributes/ADPlayerAttributeSet.h"
#include "Components/Camera/ADCombatCameraComponent.h"
#include "Components/Camera/ADCombatSequenceComponent.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Components/Input/ADAbilityQueueComponent.h"
#include "Components/StateTreeComponent.h"
#include "Components/Target/ADLockOnControlComponent.h"
#include "Game/ADPlayerController.h"
#include "GameFramework/GameplayCameraComponent.h"

AADPlayerCharacter::AADPlayerCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	AutoPossessPlayer = EAutoReceiveInput::Player0;
	AttributeSetClass = UADPlayerAttributeSet::StaticClass();

	CameraComponent = CreateDefaultSubobject<UGameplayCameraComponent>(TEXT("CameraComponent"));
	CameraComponent->SetupAttachment(GetRootComponent());
	CombatCameraComponent = CreateDefaultSubobject<UADCombatCameraComponent>(TEXT("CombatCameraComponent"));
	CombatSequenceComponent = CreateDefaultSubobject<UADCombatSequenceComponent>(TEXT("CombatSequenceComponent"));

	CombatStateTreeComponent = CreateDefaultSubobject<UStateTreeComponent>(TEXT("CombatStateTreeComponent"));
	LockOnControlComponent = CreateDefaultSubobject<UADLockOnControlComponent>(TEXT("LockOnControlComponent"));
}

void AADPlayerCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (GetCombatComponent() != nullptr)
	{
		GetCombatComponent()->OnComboWindowOpened.AddDynamic(this, &AADPlayerCharacter::HandleComboWindowOpened);
		GetCombatComponent()->OnTaggedCancelWindowOpened.AddDynamic(this, &AADPlayerCharacter::HandleTaggedCancelWindowOpened);
	}
}

void AADPlayerCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	// 关卡自动占有可能早于 PreInitializeComponents；先解析 Definition，
	// 避免默认 Player AttributeSet 抢先注册后无法替换为角色专属类型。
	ConfigureCharacterDefinitionBeforeBeginPlay();
	InitializeAbilityActorInfo();
}

void AADPlayerCharacter::UnPossessed()
{
	if (CombatSequenceComponent != nullptr)
	{
		CombatSequenceComponent->ResetCombatSequence(false);
	}
	Super::UnPossessed();
}

void AADPlayerCharacter::HandleDeath_Implementation()
{
	if (CombatSequenceComponent != nullptr)
	{
		CombatSequenceComponent->ResetCombatSequence(true);
	}
	Super::HandleDeath_Implementation();
}

UStateTreeComponent* AADPlayerCharacter::GetDefinitionStateTreeComponent() const
{
	return CombatStateTreeComponent;
}

void AADPlayerCharacter::HandleCharacterDefinitionAssemblyReady()
{
	if (AADPlayerController* PlayerController = Cast<AADPlayerController>(GetController()))
	{
		PlayerController->RefreshConfiguredInputConfiguration();
		PlayerController->RefreshCombatUIBinding();
	}
}

UStateTreeComponent* AADPlayerCharacter::GetCombatStateTreeComponent() const
{
	return CombatStateTreeComponent;
}

UADPlayerAttributeSet* AADPlayerCharacter::GetADPlayerAttributeSet() const
{
	return Cast<UADPlayerAttributeSet>(GetADBaseAttributeSet());
}

UGameplayCameraComponent* AADPlayerCharacter::GetCameraComponent() const
{
	return CameraComponent;
}

UADCombatCameraComponent* AADPlayerCharacter::GetCombatCameraComponent() const
{
	return CombatCameraComponent;
}

UADCombatSequenceComponent* AADPlayerCharacter::GetCombatSequenceComponent() const
{
	return CombatSequenceComponent;
}

void AADPlayerCharacter::SetCombatCameraLookInputLocked(bool bInLocked)
{
	bCombatCameraLookInputLocked = bInLocked;
}

void AADPlayerCharacter::SetCombatSequenceLookInputLocked(bool bInLocked)
{
	bCombatSequenceLookInputLocked = bInLocked;
}

void AADPlayerCharacter::SetLockOnLookInputLocked(bool bInLocked)
{
	bLockOnLookInputLocked = bInLocked;
}

bool AADPlayerCharacter::IsLookInputLocked() const
{
	return bCombatCameraLookInputLocked || bCombatSequenceLookInputLocked || bLockOnLookInputLocked;
}

void AADPlayerCharacter::HandleComboWindowOpened()
{
	// 输入分发与重发语义统一归 PlayerController；角色只负责把窗口时机转发过去。
	if (AADPlayerController* PlayerController = Cast<AADPlayerController>(GetController()))
	{
		PlayerController->TryResendBufferedStateTreeInput();
	}
}

void AADPlayerCharacter::HandleTaggedCancelWindowOpened(FGameplayTag WindowTag)
{
	if (AADPlayerController* PlayerController = Cast<AADPlayerController>(GetController()))
	{
		PlayerController->TryRetryBufferedDirectAbilityInput();
	}
}
