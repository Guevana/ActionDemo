#include "Components/VFX/ADCombatVFXComponent.h"

#include "AbilitySystem/Abilities/ADGameplayAbility_AttackBase.h"
#include "AbilitySystem/Data/ADCombatActionData.h"
#include "Animation/AnimInstance.h"
#include "Character/Base/ADCharacterBase.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Components/MeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/VFX/ADCombatVFXProfile.h"
#include "Core/ADLog.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"

UADCombatVFXComponent::UADCombatVFXComponent() { PrimaryComponentTick.bCanEverTick = false; }

void UADCombatVFXComponent::BeginPlay()
{
	Super::BeginPlay();
	if (const AADCharacterBase* Character = Cast<AADCharacterBase>(GetOwner()))
	{
		if (UADCombatComponent* Combat = Character->GetCombatComponent())
		{
			Combat->OnCombatActionEnded.AddUObject(this, &UADCombatVFXComponent::HandleActionEnded);
			Combat->OnCombatHitConfirmed.AddUniqueDynamic(this, &UADCombatVFXComponent::HandleCombatHitConfirmed);
		}
	}
}

void UADCombatVFXComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ResetActiveVFX();
	if (const AADCharacterBase* Character = Cast<AADCharacterBase>(GetOwner()))
	{
		if (UADCombatComponent* Combat = Character->GetCombatComponent())
		{
			Combat->OnCombatActionEnded.RemoveAll(this);
			Combat->OnCombatHitConfirmed.RemoveDynamic(this, &UADCombatVFXComponent::HandleCombatHitConfirmed);
		}
	}
	Super::EndPlay(EndPlayReason);
}

bool UADCombatVFXComponent::ResolveNotifyEvent(FName EventId, const UAnimSequenceBase* SourceAnimation, const FADCombatVFXEvent*& OutEvent, FGameplayTag& OutActionTag, int32& OutSerial) const
{
	OutEvent = nullptr;
	const AADCharacterBase* Character = Cast<AADCharacterBase>(GetOwner());
	const UADCombatComponent* Combat = Character ? Character->GetCombatComponent() : nullptr;
	if (!Character || !Combat || !SourceAnimation || GetNetMode() == NM_DedicatedServer) return false;
	const FADCombatSnapshot Snapshot = Combat->GetCombatSnapshot();
	if (!Snapshot.bHasActiveAction || !Snapshot.CurrentActionAbilityClass) return false;
	const UADGameplayAbility_AttackBase* Attack = Cast<UADGameplayAbility_AttackBase>(Snapshot.CurrentActionAbilityClass->GetDefaultObject());
	if (!Attack || !Attack->ActionData || Attack->ActionData->AttackMontage != SourceAnimation || !Attack->ActionData->CombatVFXProfile) return false;
	const UAnimInstance* AnimInstance = Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr;
	if (!AnimInstance || !AnimInstance->Montage_IsActive(Attack->ActionData->AttackMontage)) return false;
	OutEvent = Attack->ActionData->CombatVFXProfile->FindEvent(EventId);
	OutActionTag = Snapshot.CurrentActionTag;
	OutSerial = Snapshot.CurrentActionSerial;
	return OutEvent != nullptr;
}

UMeshComponent* UADCombatVFXComponent::ResolveAttachComponent(const FADCombatVFXEvent& Event) const
{
	AADCharacterBase* Character = Cast<AADCharacterBase>(GetOwner());
	USkeletalMeshComponent* CharacterMesh = Character ? Character->GetMesh() : nullptr;
	if (!CharacterMesh)
	{
		return nullptr;
	}

	const auto MatchesEvent = [&Event](const UMeshComponent* MeshComponent)
	{
		return MeshComponent
			&& MeshComponent->IsRegistered()
			&& (Event.AttachComponentTag.IsNone() || MeshComponent->ComponentHasTag(Event.AttachComponentTag))
			&& MeshComponent->DoesSocketExist(Event.AttachSocketName);
	};

	// 角色主 Mesh 保持最高优先级，避免子组件碰巧包含同名 Socket 后改变既有挂接行为。
	if (MatchesEvent(CharacterMesh))
	{
		return CharacterMesh;
	}

	TInlineComponentArray<UMeshComponent*> MeshComponents(Character);
	TArray<UMeshComponent*> Matches;
	for (UMeshComponent* MeshComponent : MeshComponents)
	{
		if (MeshComponent != CharacterMesh && MeshComponent->IsAttachedTo(CharacterMesh) && MatchesEvent(MeshComponent))
		{
			Matches.Add(MeshComponent);
		}
	}

	if (Matches.Num() == 1)
	{
		return Matches[0];
	}

	if (Matches.Num() > 1)
	{
		FString ComponentNames;
		for (const UMeshComponent* Match : Matches)
		{
			if (!ComponentNames.IsEmpty())
			{
				ComponentNames += TEXT(", ");
			}
			ComponentNames += Match->GetName();
		}
		UE_LOG(LogActionDemo, Warning, TEXT("[ActionDemo] VFX Socket 匹配到多个子网格体，已拒绝生成。Event=%s Socket=%s ComponentTag=%s Components=%s"),
			*Event.EventId.ToString(), *Event.AttachSocketName.ToString(), *Event.AttachComponentTag.ToString(), *ComponentNames);
		return nullptr;
	}

	UE_LOG(LogActionDemo, Warning, TEXT("[ActionDemo] VFX Socket 未在角色主 Mesh 或其挂载网格体中找到。Event=%s Socket=%s ComponentTag=%s"),
		*Event.EventId.ToString(), *Event.AttachSocketName.ToString(), *Event.AttachComponentTag.ToString());
	return nullptr;
}

bool UADCombatVFXComponent::ResolveSocketSnapshotTransform(const FADCombatVFXEvent& Event, FTransform& OutTransform) const
{
	const UMeshComponent* AttachComponent = ResolveAttachComponent(Event);
	if (!AttachComponent)
	{
		return false;
	}

	// 只冻结 Socket 的世界位置和旋转。武器骨骼可能带有导入缩放，Niagara 的最终缩放必须只由 Profile 控制。
	const FTransform SocketTransform = AttachComponent->GetSocketTransform(Event.AttachSocketName, RTS_World);
	const FTransform SocketTransformWithoutScale(SocketTransform.GetRotation(), SocketTransform.GetLocation(), FVector::OneVector);
	OutTransform = Event.MakeRelativeTransform() * SocketTransformWithoutScale;
	return true;
}

FTransform UADCombatVFXComponent::BuildHitTransform(const FADCombatHitEventData& HitData)
{
	FVector HitDirection = HitData.HitDirection.ContainsNaN() ? FVector::ZeroVector : HitData.HitDirection.GetSafeNormal();
	FVector HitNormal = HitData.HitNormal.ContainsNaN() ? FVector::ZeroVector : HitData.HitNormal.GetSafeNormal();
	if (HitNormal.IsNearlyZero())
	{
		HitNormal = (-HitDirection).GetSafeNormal();
	}
	if (HitNormal.IsNearlyZero())
	{
		HitNormal = FVector::UpVector;
	}

	// Z 轴贴合表面法线；X 轴优先保留攻击方向在表面上的投影，避免绕法线产生不稳定滚转。
	const FVector SurfaceDirection = FVector::VectorPlaneProject(HitDirection, HitNormal).GetSafeNormal();
	const FQuat HitRotation = SurfaceDirection.IsNearlyZero()
		? FRotationMatrix::MakeFromZ(HitNormal).ToQuat()
		: FRotationMatrix::MakeFromZX(HitNormal, SurfaceDirection).ToQuat();
	return FTransform(HitRotation, HitData.HitLocation, FVector::OneVector);
}

void UADCombatVFXComponent::ApplyUserParameters(UNiagaraComponent* Component, const FADCombatVFXEvent& Event) const
{
	if (!Component)
	{
		return;
	}

	for (const FADCombatVFXUserParameter& Parameter : Event.UserParameters)
	{
		switch (Parameter.Type)
		{
		case EADCombatVFXUserParameterType::Float:
			Component->SetVariableFloat(Parameter.ParameterName, Parameter.FloatValue);
			break;
		case EADCombatVFXUserParameterType::Int:
			Component->SetVariableInt(Parameter.ParameterName, Parameter.IntValue);
			break;
		case EADCombatVFXUserParameterType::Bool:
			Component->SetVariableBool(Parameter.ParameterName, Parameter.BoolValue);
			break;
		case EADCombatVFXUserParameterType::Vector:
			Component->SetVariableVec3(Parameter.ParameterName, Parameter.VectorValue);
			break;
		case EADCombatVFXUserParameterType::LinearColor:
			Component->SetVariableLinearColor(Parameter.ParameterName, Parameter.LinearColorValue);
			break;
		case EADCombatVFXUserParameterType::Object:
			Component->SetVariableObject(Parameter.ParameterName, Parameter.ObjectValue);
			break;
		default:
			break;
		}
	}
}

FTransform UADCombatVFXComponent::BuildCharacterTransform(const FADCombatVFXEvent& Event, const ACharacter& Character)
{
	FTransform Anchor = Character.GetActorTransform();
	if (Event.SpawnMode == EADCombatVFXSpawnMode::AtCharacterFeet)
	{
		const UCharacterMovementComponent* Movement = Character.GetCharacterMovement();
		if (Movement && Movement->UpdatedComponent)
		{
			FVector Feet = Movement->GetActorFeetLocation();
			// 传送或下台阶后的第一帧，胶囊底与地面可能仍有距离。只在触发时查可行走面，
			// 不复用上一位置的缓存。K2_FindFloor 会保留移动组件下次更新地面的请求。
			FFindFloorResult Floor;
			Movement->K2_FindFloor(Anchor.GetLocation(), Floor);
			if (Floor.IsWalkableFloor())
			{
				Feet += Movement->GetGravityDirection() * Floor.GetDistanceToFloor();
			}
			Anchor.SetLocation(Feet);
		}
	}
	return Event.MakeRelativeTransform() * Anchor;
}

UNiagaraComponent* UADCombatVFXComponent::SpawnEvent(const FADCombatVFXEvent& Event, const FTransform* HitTransform, bool bWindow) const
{
	AADCharacterBase* Character = Cast<AADCharacterBase>(GetOwner());
	if (!Character || !Event.NiagaraSystem || GetNetMode() == NM_DedicatedServer)
	{
		return nullptr;
	}
	const ENCPoolMethod Pool = bWindow ? ENCPoolMethod::ManualRelease : ENCPoolMethod::AutoRelease;
	const FTransform RelativeTransform = Event.MakeRelativeTransform();
	UNiagaraComponent* SpawnedComponent = nullptr;
	if (Event.SpawnMode == EADCombatVFXSpawnMode::Attached)
	{
		UMeshComponent* AttachComponent = ResolveAttachComponent(Event);
		if (!AttachComponent) return nullptr;
		SpawnedComponent = UNiagaraFunctionLibrary::SpawnSystemAttached(Event.NiagaraSystem, AttachComponent, Event.AttachSocketName,
			RelativeTransform.GetLocation(), Event.RelativeRotation, RelativeTransform.GetScale3D(),
			EAttachLocation::SnapToTarget, !bWindow, Pool, false, false);
	}
	else if (Event.SpawnMode == EADCombatVFXSpawnMode::AtSocketSnapshot)
	{
		FTransform SnapshotTransform;
		if (!ResolveSocketSnapshotTransform(Event, SnapshotTransform)) return nullptr;
		SpawnedComponent = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Event.NiagaraSystem,
			SnapshotTransform.GetLocation(), SnapshotTransform.Rotator(), SnapshotTransform.GetScale3D(), !bWindow, false, Pool, false);
	}
	else if (Event.SpawnMode == EADCombatVFXSpawnMode::AtCharacterLocation || Event.SpawnMode == EADCombatVFXSpawnMode::AtCharacterFeet)
	{
		const FTransform Transform = BuildCharacterTransform(Event, *Character);
		SpawnedComponent = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Event.NiagaraSystem,
			Transform.GetLocation(), Transform.Rotator(), Transform.GetScale3D(), !bWindow, false, Pool, false);
	}
	else if (Event.SpawnMode == EADCombatVFXSpawnMode::AtHitLocation)
	{
		if (!HitTransform)
		{
			UE_LOG(LogActionDemo, Warning, TEXT("[ActionDemo] 命中位置 VFX 缺少命中 Transform，已拒绝生成。Event=%s"), *Event.EventId.ToString());
			return nullptr;
		}
		const FTransform Transform = RelativeTransform * *HitTransform;
		SpawnedComponent = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Event.NiagaraSystem,
			Transform.GetLocation(), Transform.Rotator(), Transform.GetScale3D(), !bWindow, false, Pool, false);
	}
	else
	{
		UE_LOG(LogActionDemo, Warning, TEXT("[ActionDemo] VFX 使用未知生成模式，已拒绝生成。Event=%s"), *Event.EventId.ToString());
		return nullptr;
	}

	if (SpawnedComponent)
	{
		ApplyUserParameters(SpawnedComponent, Event);
		SpawnedComponent->Activate(true);
		UE_LOG(LogActionDemo, Verbose, TEXT("[ActionDemo] VFX 已生成。Event=%s Mode=%s Component=%s Transform=%s"),
			*Event.EventId.ToString(),
			*StaticEnum<EADCombatVFXSpawnMode>()->GetNameStringByValue(static_cast<int64>(Event.SpawnMode)),
			*SpawnedComponent->GetName(),
			*SpawnedComponent->GetComponentTransform().ToHumanReadableString());
	}
	else
	{
		UE_LOG(LogActionDemo, Warning, TEXT("[ActionDemo] Niagara 生成失败。Event=%s Mode=%s System=%s"),
			*Event.EventId.ToString(),
			*StaticEnum<EADCombatVFXSpawnMode>()->GetNameStringByValue(static_cast<int64>(Event.SpawnMode)),
			*GetNameSafe(Event.NiagaraSystem));
	}
	return SpawnedComponent;
}

void UADCombatVFXComponent::PlayNotifyBurst(FName EventId, const UAnimSequenceBase* SourceAnimation)
{
	const FADCombatVFXEvent* Event;
	FGameplayTag ActionTag;
	int32 ActionSerial;
	if (ResolveNotifyEvent(EventId, SourceAnimation, Event, ActionTag, ActionSerial)
		&& Event->EventKind == EADCombatVFXEventKind::Burst)
	{
		SpawnEvent(*Event, nullptr, false);
	}
}

#if WITH_DEV_AUTOMATION_TESTS
const UNiagaraComponent* UADCombatVFXComponent::DebugFindWindow(FName EventId, int32 Serial) const
{
	const FWindowInstance* Window = ActiveWindows.FindByPredicate([&](const FWindowInstance& Instance)
	{
		return Instance.EventId == EventId && Instance.ActionSerial == Serial && Instance.Component.IsValid();
	});
	return Window ? Window->Component.Get() : nullptr;
}
#endif

void UADCombatVFXComponent::BeginNotifyWindow(FName EventId, const UAnimSequenceBase* SourceAnimation, uint32 NotifyInstanceId)
{
	const FADCombatVFXEvent* Event;
	FGameplayTag ActionTag;
	int32 ActionSerial;
	if (!ResolveNotifyEvent(EventId, SourceAnimation, Event, ActionTag, ActionSerial)
		|| Event->EventKind != EADCombatVFXEventKind::Window)
	{
		return;
	}

	if (NotifyInstanceId == uint32(INDEX_NONE) || ActiveWindows.ContainsByPredicate([&](const FWindowInstance& Existing)
		{ return Existing.NotifyInstanceId == NotifyInstanceId && Existing.ActionSerial == ActionSerial; }))
	{
		return;
	}

	if (UNiagaraComponent* Component = SpawnEvent(*Event, nullptr, true))
	{
		FWindowInstance& Instance = ActiveWindows.AddDefaulted_GetRef();
		Instance.ActionTag = ActionTag;
		Instance.ActionSerial = ActionSerial;
		Instance.SourceAnimation = SourceAnimation;
		Instance.NotifyInstanceId = NotifyInstanceId;
		Instance.EventId = EventId;
		Instance.Component = Component;
		Instance.bAllowTail = Event->bAllowTailAfterWindow;
	}
}

void UADCombatVFXComponent::EndNotifyWindow(FName EventId, const UAnimSequenceBase* SourceAnimation, uint32 NotifyInstanceId)
{
	const AADCharacterBase* Character = Cast<AADCharacterBase>(GetOwner());
	const FADCombatSnapshot Snapshot = Character && Character->GetCombatComponent() ? Character->GetCombatComponent()->GetCombatSnapshot() : FADCombatSnapshot();
	for (int32 Index = ActiveWindows.Num() - 1; Index >= 0; --Index)
	{
		FWindowInstance& Instance = ActiveWindows[Index];
		if (Instance.ActionTag == Snapshot.CurrentActionTag
			&& Instance.ActionSerial == Snapshot.CurrentActionSerial
			&& Instance.SourceAnimation == SourceAnimation
			&& Instance.NotifyInstanceId == NotifyInstanceId
			&& Instance.EventId == EventId)
		{
			StopWindow(Instance);
			ActiveWindows.RemoveAtSwap(Index);
		}
	}
}

void UADCombatVFXComponent::StopWindow(FWindowInstance& Instance)
{
	if (!Instance.Component.IsValid())
	{
		return;
	}

	if (Instance.bAllowTail)
	{
		// ReleaseToPool 会停止继续生成，并在 Niagara 自然完成后回池；不要提前 Deactivate 导致立即回收。
		Instance.Component->ReleaseToPool();
	}
	else
	{
		// Window components use ManualRelease pooling. End particles immediately, then
		// return ownership to the pool instead of destroying a still-pooled component.
		Instance.Component->DeactivateImmediate();
		if (!Instance.Component.IsValid()) return;
		if (Instance.Component->PoolingMethod == ENCPoolMethod::ManualRelease)
			Instance.Component->ReleaseToPool();
		else
			Instance.Component->DestroyComponent();
	}
}

void UADCombatVFXComponent::HandleActionEnded(FGameplayTag ActionTag, int32 ActionSerial)
{
	for (int32 Index = ActiveWindows.Num() - 1; Index >= 0; --Index)
	{
		if (ActiveWindows[Index].ActionTag == ActionTag && ActiveWindows[Index].ActionSerial == ActionSerial)
		{
			StopWindow(ActiveWindows[Index]);
			ActiveWindows.RemoveAtSwap(Index);
		}
	}
}

void UADCombatVFXComponent::ResetActiveVFX()
{
	for (FWindowInstance& Instance : ActiveWindows)
	{
		StopWindow(Instance);
	}
	ActiveWindows.Reset();
}

FName UADCombatVFXComponent::ResolveHitEventId(EADCombatImpactStrength Strength)
{
	switch (Strength)
	{
	case EADCombatImpactStrength::Light:
		return TEXT("Hit.Light");
	case EADCombatImpactStrength::Medium:
		return TEXT("Hit.Medium");
	case EADCombatImpactStrength::Heavy:
		return TEXT("Hit.Heavy");
	case EADCombatImpactStrength::Burst:
		return TEXT("Hit.Burst");
	default:
		return NAME_None;
	}
}

void UADCombatVFXComponent::PlayHitEvent(const FADCombatHitEventData& HitData)
{
	const AADCharacterBase* Character = Cast<AADCharacterBase>(GetOwner());
	if (!Character || Character != HitData.InstigatorCharacter || !IsValid(HitData.TargetCharacter)
		|| Character->IsDead() || HitData.TargetCharacter->IsDead() || HitData.HitLocation.ContainsNaN())
	{
		return;
	}

	const FName EventId = ResolveHitEventId(HitData.ImpactStrength);
	if (EventId.IsNone() || HitData.CombatVFXProfile == nullptr)
	{
		return;
	}

	const FADCombatVFXEvent* Event = HitData.CombatVFXProfile ? HitData.CombatVFXProfile->FindEvent(EventId) : nullptr;
	if (!Event)
	{
		return;
	}
	if (Event->EventKind != EADCombatVFXEventKind::Hit
		|| Event->SpawnMode != EADCombatVFXSpawnMode::AtHitLocation
		|| Event->NiagaraSystem == nullptr)
	{
		UE_LOG(LogActionDemo, Warning,
			TEXT("[ActionDemo] 命中 VFX 事件配置无效。Profile=%s Event=%s Kind=%s Mode=%s System=%s"),
			*GetNameSafe(HitData.CombatVFXProfile), *EventId.ToString(),
			*StaticEnum<EADCombatVFXEventKind>()->GetNameStringByValue(static_cast<int64>(Event->EventKind)),
			*StaticEnum<EADCombatVFXSpawnMode>()->GetNameStringByValue(static_cast<int64>(Event->SpawnMode)),
			*GetNameSafe(Event->NiagaraSystem));
		return;
	}

	const FTransform HitTransform = BuildHitTransform(HitData);
	if (UNiagaraComponent* Component = SpawnEvent(*Event, &HitTransform, false))
	{
#if WITH_DEV_AUTOMATION_TESTS
		++DebugHitEventCount;
		DebugLastHitEventId = EventId;
		DebugLastHitTransform = Component->GetComponentTransform();
#endif
	}
}

void UADCombatVFXComponent::HandleCombatHitConfirmed(const FADCombatHitEventData& HitData)
{
	PlayHitEvent(HitData);
}
