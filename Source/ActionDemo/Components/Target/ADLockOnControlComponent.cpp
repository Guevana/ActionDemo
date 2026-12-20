#include "Components/Target/ADLockOnControlComponent.h"

#include "AbilitySystem/ADAbilitySystemComponent.h"
#include "Animation/AnimInstance.h"
#include "Character/Base/ADCharacterBase.h"
#include "Character/Player/ADPlayerCharacter.h"
#include "Components/Camera/ADLockOnFramingCameraNode.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/Target/ADTargetingComponent.h"
#include "Core/CameraNodeEvaluator.h"
#include "Core/ADLog.h"
#include "Core/CameraRigAsset.h"
#include "Core/CameraVariableAssets.h"
#include "Core/CameraVariableTable.h"
#include "Core/Tags/ADGameplayTags.h"
#include "Game/ADPlayerController.h"
#include "Game/ADPlayerMovementMath.h"
#include "GameFramework/Controller.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameplayCameraComponent.h"

UADLockOnControlComponent::UADLockOnControlComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UADLockOnControlComponent::BeginPlay()
{
	Super::BeginPlay();

	OwnerCharacter = Cast<AADCharacterBase>(GetOwner());
	TargetingComponent = OwnerCharacter != nullptr ? OwnerCharacter->GetTargetingComponent() : nullptr;

	if (TargetingComponent != nullptr)
	{
		TargetingComponent->OnTargetChanged.AddUniqueDynamic(this, &UADLockOnControlComponent::HandleTargetChanged);
		if (IsValidLockTarget(TargetingComponent->CurrentTarget))
		{
			StartLockControl();
		}
	}
}

void UADLockOnControlComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (TargetingComponent != nullptr)
	{
		TargetingComponent->OnTargetChanged.RemoveDynamic(this, &UADLockOnControlComponent::HandleTargetChanged);
	}

	StopLockControl(true);

	Super::EndPlay(EndPlayReason);
}

void UADLockOnControlComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (OwnerCharacter == nullptr || OwnerCharacter->IsDead() || TargetingComponent == nullptr)
	{
		StopLockControl(true);
		return;
	}

	AActor* CurrentTarget = TargetingComponent->CurrentTarget;
	if (!IsValidLockTarget(CurrentTarget))
	{
		StopLockControl(true);
		return;
	}

	const bool bIsSprinting = IsOwnerSprinting();
	if (bFaceTargetWhileLocked)
	{
		ApplyLockMovementRotationSettings(bIsSprinting);
		if (FADPlayerMovementMath::ShouldFaceLockOnTarget(true, bIsSprinting, IsOwnerMontagePlaying()))
		{
			UpdateFacingRotation(DeltaTime, CurrentTarget);
		}
	}

	UpdateLockOnTargetLocation(CurrentTarget);
}

void UADLockOnControlComponent::HandleTargetChanged(AActor* OldTarget, AActor* NewTarget)
{
	if (IsValidLockTarget(NewTarget))
	{
		StartLockControl();
	}
	else
	{
		StopLockControl(true);
	}
}

void UADLockOnControlComponent::StartLockControl()
{
	if (OwnerCharacter == nullptr)
	{
		return;
	}

	if (bFaceTargetWhileLocked)
	{
		CacheMovementRotationSettings();
		ApplyLockMovementRotationSettings(IsOwnerSprinting());
	}

	ApplyControllerMovementMode(TargetingComponent != nullptr ? TargetingComponent->CurrentTarget : nullptr);

	StartLockOnFramingRig();
	if (AADPlayerCharacter* PlayerCharacter = Cast<AADPlayerCharacter>(OwnerCharacter))
	{
		PlayerCharacter->SetLockOnLookInputLocked(true);
	}

	bLockControlActive = true;
	// 即使不驱动角色朝向，也必须持续更新 GCS 目标位置变量。
	SetComponentTickEnabled(true);
}

void UADLockOnControlComponent::StopLockControl(bool bRestoreMovementSettings)
{
	StopLockOnFramingRig();
	if (AADPlayerCharacter* PlayerCharacter = Cast<AADPlayerCharacter>(OwnerCharacter))
	{
		PlayerCharacter->SetLockOnLookInputLocked(false);
	}

	if (!bLockControlActive && !bHasCachedMovementRotationSettings)
	{
		ClearControllerMovementMode();
		SetComponentTickEnabled(false);
		return;
	}

	bLockControlActive = false;
	SetComponentTickEnabled(false);

	if (bRestoreMovementSettings)
	{
		RestoreMovementRotationSettings();
	}

	ClearControllerMovementMode();
}

void UADLockOnControlComponent::CacheMovementRotationSettings()
{
	if (bHasCachedMovementRotationSettings || !bFaceTargetWhileLocked || !bOverrideMovementRotation || OwnerCharacter == nullptr)
	{
		return;
	}

	if (const UCharacterMovementComponent* MovementComponent = OwnerCharacter->GetCharacterMovement())
	{
		bCachedOrientRotationToMovement = MovementComponent->bOrientRotationToMovement;
		bCachedUseControllerDesiredRotation = MovementComponent->bUseControllerDesiredRotation;
		bHasCachedMovementRotationSettings = true;
	}
}

void UADLockOnControlComponent::ApplyLockMovementRotationSettings(bool bOrientToMovement) const
{
	if (!bFaceTargetWhileLocked || !bOverrideMovementRotation || OwnerCharacter == nullptr)
	{
		return;
	}

	if (UCharacterMovementComponent* MovementComponent = OwnerCharacter->GetCharacterMovement())
	{
		// Walk 由组件手动朝向锁定目标；Sprint 则交还 CharacterMovement 朝实际输入/加速度旋转。
		MovementComponent->bOrientRotationToMovement = bOrientToMovement;
		MovementComponent->bUseControllerDesiredRotation = false;
	}
}

bool UADLockOnControlComponent::IsOwnerSprinting() const
{
	const UADAbilitySystemComponent* AbilitySystemComponent = OwnerCharacter != nullptr
		? OwnerCharacter->GetADAbilitySystemComponent()
		: nullptr;
	return AbilitySystemComponent != nullptr
		&& AbilitySystemComponent->HasMatchingGameplayTag(ADGameplayTags::State_Sprint);
}

bool UADLockOnControlComponent::IsOwnerMontagePlaying() const
{
	const UAnimInstance* AnimInstance = OwnerCharacter != nullptr && OwnerCharacter->GetMesh() != nullptr
		? OwnerCharacter->GetMesh()->GetAnimInstance()
		: nullptr;
	// 包含 AttackFinished 后仍在播放的收刀段与 Blend Out，直到 Montage 完全退出才恢复锁敌转向。
	return AnimInstance != nullptr && AnimInstance->IsAnyMontagePlaying();
}

void UADLockOnControlComponent::RestoreMovementRotationSettings()
{
	if (!bHasCachedMovementRotationSettings || !bOverrideMovementRotation || OwnerCharacter == nullptr)
	{
		bHasCachedMovementRotationSettings = false;
		return;
	}

	if (UCharacterMovementComponent* MovementComponent = OwnerCharacter->GetCharacterMovement())
	{
		MovementComponent->bOrientRotationToMovement = bCachedOrientRotationToMovement;
		MovementComponent->bUseControllerDesiredRotation = bCachedUseControllerDesiredRotation;
	}

	bHasCachedMovementRotationSettings = false;
}

void UADLockOnControlComponent::UpdateFacingRotation(float DeltaTime, const AActor* CurrentTarget) const
{
	if (OwnerCharacter == nullptr || CurrentTarget == nullptr)
	{
		return;
	}

	FVector ToTarget = CurrentTarget->GetActorLocation() - OwnerCharacter->GetActorLocation();
	ToTarget.Z = 0.0f;

	if (ToTarget.SizeSquared() <= FMath::Square(MinRotationDistance))
	{
		return;
	}

	const FRotator CurrentRotation = OwnerCharacter->GetActorRotation();
	const FRotator DesiredYawRotation(0.0f, ToTarget.Rotation().Yaw, 0.0f);
	const FRotator CurrentYawRotation(0.0f, CurrentRotation.Yaw, 0.0f);
	const FRotator InterpolatedYawRotation = FMath::RInterpTo(CurrentYawRotation, DesiredYawRotation, DeltaTime, RotationInterpSpeed);

	FRotator NewRotation = CurrentRotation;
	NewRotation.Yaw = InterpolatedYawRotation.Yaw;
	OwnerCharacter->SetActorRotation(NewRotation);
}

void UADLockOnControlComponent::ApplyControllerMovementMode(AActor* CurrentTarget) const
{
	if (!bUpdateControllerMovementModeWhileLocked || !IsValidLockTarget(CurrentTarget) || OwnerCharacter == nullptr)
	{
		return;
	}

	AADPlayerController* PlayerController = Cast<AADPlayerController>(OwnerCharacter->GetController());
	if (PlayerController == nullptr)
	{
		return;
	}

	PlayerController->SetLockOnMovementMode(
		CurrentTarget,
		LockOnMoveMinTargetDistance,
		bAllowLockOnForwardMoveAtCloseRange);
}

void UADLockOnControlComponent::ClearControllerMovementMode() const
{
	if (!bUpdateControllerMovementModeWhileLocked || OwnerCharacter == nullptr)
	{
		return;
	}

	AADPlayerController* PlayerController = Cast<AADPlayerController>(OwnerCharacter->GetController());
	if (PlayerController != nullptr)
	{
		PlayerController->SetFreeMovementMode();
	}
}

bool UADLockOnControlComponent::IsValidLockTarget(const AActor* Target) const
{
	return AADCharacterBase::IsAliveCombatTarget(Target, OwnerCharacter);
}

void UADLockOnControlComponent::StartLockOnFramingRig()
{
	// 相机不再写 ControlRotation；角色朝向仍由 UpdateFacingRotation 负责。
	AADPlayerCharacter* PlayerCharacter = Cast<AADPlayerCharacter>(OwnerCharacter);
	UCameraRigAsset* CameraRig = ResolveLockOnFramingRig();
	if (PlayerCharacter == nullptr || PlayerCharacter->GetCameraComponent() == nullptr || CameraRig == nullptr
		|| !PlayerCharacter->GetCameraComponent()->HasCameraSystem()
		|| !PlayerCharacter->GetCameraComponent()->GetEvaluationContext().IsValid())
	{
		return;
	}

	AActor* CurrentTarget = TargetingComponent != nullptr ? TargetingComponent->CurrentTarget : nullptr;
	if (!IsValidLockTarget(CurrentTarget))
	{
		return;
	}

	// 目标切换时先停旧 Rig，新的 Evaluator 从零累计本次 Pitch 偏移。
	StopLockOnFramingRig();
	UpdateLockOnTargetLocation(CurrentTarget);
	ActiveLockOnFramingRigID = PlayerCharacter->GetCameraComponent()->StartGlobalCameraModifierRig(
		CameraRig,
		LockOnCameraOrderKey);
	if (!ActiveLockOnFramingRigID.IsValid())
	{
		UE_LOG(LogActionDemo, Warning, TEXT("锁敌安全区 Rig 启动失败：Gameplay Camera 尚未激活或 Rig 无效。"));
	}
}

void UADLockOnControlComponent::StopLockOnFramingRig()
{
	AADPlayerCharacter* PlayerCharacter = Cast<AADPlayerCharacter>(OwnerCharacter);
	if (PlayerCharacter != nullptr && PlayerCharacter->GetCameraComponent() != nullptr
		&& PlayerCharacter->GetCameraComponent()->HasCameraSystem() && ActiveLockOnFramingRigID.IsValid())
	{
		PlayerCharacter->GetCameraComponent()->StopCameraModifierRig(ActiveLockOnFramingRigID, true);
	}

	ActiveLockOnFramingRigID = FCameraRigInstanceID();
	UpdateLockOnTargetLocation(nullptr);
}

void UADLockOnControlComponent::UpdateLockOnTargetLocation(const AActor* CurrentTarget) const
{
	AADPlayerCharacter* PlayerCharacter = Cast<AADPlayerCharacter>(OwnerCharacter);
	UVector3dCameraVariable* TargetLocationVariable = ResolveLockOnTargetLocationVariable();
	// EndPlay 可能晚于相机停用；失效的共享数据无需再清零。
	if (PlayerCharacter == nullptr || PlayerCharacter->GetCameraComponent() == nullptr || TargetLocationVariable == nullptr
		|| !PlayerCharacter->GetCameraComponent()->GetEvaluationContext().IsValid())
	{
		return;
	}

	const auto CameraData = PlayerCharacter->GetCameraComponent()->GetInitialResult();
	UE::Cameras::FCameraNodeEvaluationResult* CameraResult = CameraData.GetResult();
	if (CameraResult == nullptr)
	{
		return;
	}

	FCameraVariableDefinition ExistingDefinition;
	if (!CameraResult->VariableTable.TryGetVariableDefinition(
		TargetLocationVariable->GetVariableID(),
		ExistingDefinition))
	{
		// Modifier Rig 的变量不会预先存在于共享 Evaluation Data；先注册，TrySetValue 才会实际写入。
		FCameraVariableDefinition VariableDefinition = TargetLocationVariable->GetVariableDefinition();
		VariableDefinition.bIsPrivate = false;
		CameraResult->VariableTable.AddVariable(VariableDefinition);
	}

	// ActorLocation 是角色中心锚点；不使用骨骼或包围盒，避免资产尺度改变构图规则。
	CameraResult->VariableTable.TrySetValue<FVector3d>(
		TargetLocationVariable->GetVariableID(),
		FVector3d(CurrentTarget != nullptr ? CurrentTarget->GetActorLocation() : FVector::ZeroVector));
}

UCameraRigAsset* UADLockOnControlComponent::ResolveLockOnFramingRig()
{
	if (LockOnFramingCameraRig != nullptr && Cast<UADLockOnFramingCameraNode>(LockOnFramingCameraRig->GetRootNode()) != nullptr)
	{
		return LockOnFramingCameraRig;
	}

	if (RuntimeLockOnFramingRig == nullptr)
	{
		RuntimeLockOnFramingRig = NewObject<UCameraRigAsset>(this, TEXT("RuntimeLockOnFramingRig"));
		RuntimeLockOnTargetLocationVariable = NewObject<UVector3dCameraVariable>(
			RuntimeLockOnFramingRig,
			TEXT("RuntimeLockOnTargetLocationVariable"));
		UADLockOnFramingCameraNode* FramingNode = NewObject<UADLockOnFramingCameraNode>(
			RuntimeLockOnFramingRig,
			TEXT("RuntimeLockOnFramingNode"));
		FramingNode->TargetLocation.Variable = RuntimeLockOnTargetLocationVariable;
		FramingNode->TargetLocation.VariableID = RuntimeLockOnTargetLocationVariable->GetVariableID();
		RuntimeLockOnFramingRig->RootNode = FramingNode;
		RuntimeLockOnFramingRig->BuildCameraRig();
	}

	return RuntimeLockOnFramingRig;
}

UVector3dCameraVariable* UADLockOnControlComponent::ResolveLockOnTargetLocationVariable() const
{
	// Camera Variable 是 Collection 资产的内部对象，无法由普通蓝图对象选择器稳定引用。
	// 因此以当前 Rig 根节点的 TargetLocation 为唯一配置源，避免组件与 Rig 选到不同变量。
	if (const UADLockOnFramingCameraNode* FramingNode = LockOnFramingCameraRig != nullptr
		? Cast<UADLockOnFramingCameraNode>(LockOnFramingCameraRig->GetRootNode())
		: nullptr)
	{
		return FramingNode->TargetLocation.Variable;
	}

	return RuntimeLockOnTargetLocationVariable;
}
