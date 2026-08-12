#include "Character/Player/ADPlayerCharacter.h"

#include "AbilitySystem/ADAbilitySystemComponent.h"
#include "AbilitySystem/Attributes/ADPlayerAttributeSet.h"
#include "Camera/CameraComponent.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Components/Input/ADAbilityQueueComponent.h"
#include "Components/StateTreeComponent.h"
#include "Components/Target/ADLockOnControlComponent.h"
#include "Game/ADPlayerController.h"
#include "GameFramework/SpringArmComponent.h"

AADPlayerCharacter::AADPlayerCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	AutoPossessPlayer = EAutoReceiveInput::Player0;
	AttributeSetClass = UADPlayerAttributeSet::StaticClass();

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(GetRootComponent());
	CameraBoom->TargetArmLength = CameraBoomLength;
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bDoCollisionTest = true;
	CameraBoom->ProbeChannel = ECC_Camera;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	CombatStateTreeComponent = CreateDefaultSubobject<UStateTreeComponent>(TEXT("CombatStateTreeComponent"));
	LockOnControlComponent = CreateDefaultSubobject<UADLockOnControlComponent>(TEXT("LockOnControlComponent"));
}

void AADPlayerCharacter::BeginPlay()
{
	Super::BeginPlay();

	CameraBoom->TargetArmLength = CameraBoomLength;

	if (GetCombatComponent() != nullptr)
	{
		GetCombatComponent()->OnComboWindowOpened.AddDynamic(this, &AADPlayerCharacter::HandleComboWindowOpened);
		GetCombatComponent()->OnTaggedCancelWindowOpened.AddDynamic(this, &AADPlayerCharacter::HandleTaggedCancelWindowOpened);
	}
}

void AADPlayerCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	InitializeAbilityActorInfo();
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
