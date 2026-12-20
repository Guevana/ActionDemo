#include "Components/Combat/ADHitDetectionComponent.h"
#include "Core/ADLog.h"
#include "Components/Combat/ADAttackPredictionComponent.h"
#include "Components/Combat/ADDefenseComponent.h"

#include "Animation/AnimSequenceBase.h"
#include "Character/Base/ADCharacterBase.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Components/Combat/ADCombatProjectile.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

namespace
{
	TAutoConsoleVariable<int32> CVarADHitDetectionDebug(
		TEXT("ad.HitDetection.Debug"),
		0,
		TEXT("0=off, 1=current hit volumes, 2=full sampled path and confirmed hits"),
		ECVF_Cheat);
}

UADHitDetectionComponent::UADHitDetectionComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UADHitDetectionComponent::BeginHitWindow(
	const int32 NotifyInstanceID,
	UAnimSequenceBase* SourceAnimation,
	UADHitDetectionProfile* Profile,
	USkeletalMeshComponent* SourceMeshComp,
	UAnimNotifyState* Notify)
{
	if (NotifyInstanceID == INDEX_NONE || !Notify || !Profile || !SourceMeshComp)
	{
		UE_LOG(LogActionDemo, Warning, TEXT("[ActionDemo] Hit window skipped: invalid notify, id, profile, or source mesh."));
		return;
	}

	AADCharacterBase* OwnerCharacter = GetOwnerCharacter();
	UADCombatComponent* CombatComponent = OwnerCharacter != nullptr ? OwnerCharacter->GetCombatComponent() : nullptr;
	if (OwnerCharacter == nullptr || OwnerCharacter->IsDead() || CombatComponent == nullptr
		|| SourceMeshComp != OwnerCharacter->GetMesh() || !CombatComponent->IsCurrentActionAnimation(SourceAnimation))
	{
		return;
	}

	FADHitSourceContext SourceContext;
	if (!CombatComponent->CaptureHitSourceContext(Profile->HitEventTag, SourceContext))
	{
		UE_LOG(
			LogActionDemo,
			Warning,
			TEXT("[ActionDemo] Hit window skipped: no active attack context. Profile=%s NotifyID=%d"),
			*GetNameSafe(Profile),
			NotifyInstanceID);
		return;
	}
	SourceContext.TargetReaction = Profile->TargetReaction;
	SourceContext.HitStop = Profile->HitStop;
	// 命中强度与音频 Profile 一样在窗口开始时冻结，迟到的投射物命中只会消费快照。
	SourceContext.ImpactStrength = Profile->ImpactStrength;

	// 同一通知重复 Begin 不得重建窗口而丢失命中去重或新的防御身份。
	if (ActiveWindows.Contains(NotifyInstanceID))
	{
		return;
	}
	const FADHitWindowIdentity Identity = OwnerCharacter->GetAttackPredictionComponent()->BeginWindow(Notify, SourceContext.SourceActionSerial);
	if (!Identity.IsValid())
	{
		return;
	}

	FActiveHitWindow& Window = ActiveWindows.Add(NotifyInstanceID);
	Window.SourceAnimation = SourceAnimation;
	Window.Profile = Profile;
	Window.SourceMeshComponent = SourceMeshComp;
	Window.SourceContext = SourceContext;
	Window.Identity = Identity;

	UE_LOG(
		LogActionDemo,
		Log,
		TEXT("[ActionDemo] Hit window begin. Profile=%s NotifyID=%d Action=%s Serial=%d"),
		*GetNameSafe(Profile),
		NotifyInstanceID,
		*SourceContext.SourceActionTag.ToString(),
		SourceContext.SourceActionSerial);

	if (Profile->Mode == EADHitDetectionMode::WindowBoundProjectile)
	{
		SpawnWindowProjectile(NotifyInstanceID);
		return;
	}

	Window.VolumeStates.SetNum(Profile->Volumes.Num());
	for (int32 VolumeIndex = 0; VolumeIndex < Profile->Volumes.Num(); ++VolumeIndex)
	{
		InitializeVolumeState(Window, VolumeIndex);
	}
	EvaluateWindow(NotifyInstanceID, Window);
}

void UADHitDetectionComponent::UpdateHitWindow(
	const int32 NotifyInstanceID,
	UAnimSequenceBase* SourceAnimation,
	const float DeltaTime)
{
	FActiveHitWindow* Window = ActiveWindows.Find(NotifyInstanceID);
	if (Window == nullptr || Window->SourceAnimation.Get() != SourceAnimation)
	{
		return;
	}

	if (!IsWindowContextCurrent(*Window))
	{
		EndHitWindowInternal(NotifyInstanceID);
		return;
	}

	UADHitDetectionProfile* Profile = Window->Profile.Get();
	if (Profile == nullptr || Profile->Mode != EADHitDetectionMode::VolumeSet)
	{
		return;
	}

	EvaluateWindow(NotifyInstanceID, *Window);
}

void UADHitDetectionComponent::EndHitWindow(const int32 NotifyInstanceID, UAnimSequenceBase* SourceAnimation)
{
	const FActiveHitWindow* Window = ActiveWindows.Find(NotifyInstanceID);
	if (Window == nullptr || Window->SourceAnimation.Get() != SourceAnimation)
	{
		return;
	}
	EndHitWindowInternal(NotifyInstanceID);
}

void UADHitDetectionComponent::ResetHitWindows()
{
	// 先交还全部窗口身份。销毁 Actor 时触发的回调可能重开同名窗口。
	TMap<int32, FActiveHitWindow> Closing = MoveTemp(ActiveWindows);
	for (const auto& Pair : Closing)
	{
		ReleaseHitWindow(Pair.Key, Pair.Value);
	}
}

bool UADHitDetectionComponent::SubmitProjectileHit(
	const int32 NotifyInstanceID,
	const AADCombatProjectile& Projectile,
	AActor* HitActor,
	bool bFromSweep,
	const FHitResult& HitResult)
{
	const FActiveHitWindow* Window = ActiveWindows.Find(NotifyInstanceID);
	if (!Window || Window->Projectile.Get() != &Projectile || !Window->HitActors.IsEmpty())
	{
		return false;
	}
	if (!IsWindowContextCurrent(*Window))
	{
		EndHitWindowInternal(NotifyInstanceID);
		return false;
	}

	// 生成或瞬移时的 Overlap 没有 Sweep 数据，(0,0,0) 也可能是合法的扫掠起点。
	const FVector Probe = bFromSweep ? FVector(HitResult.TraceStart) : Projectile.GetActorLocation();
	return ProcessHitResult(NotifyInstanceID, HitActor, HitResult, Probe,
		bFromSweep ? Probe : GetOwner()->GetActorLocation(), bFromSweep);
}

void UADHitDetectionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ResetHitWindows();
	Super::EndPlay(EndPlayReason);
}

AADCharacterBase* UADHitDetectionComponent::GetOwnerCharacter() const
{
	return Cast<AADCharacterBase>(GetOwner());
}

bool UADHitDetectionComponent::IsWindowContextCurrent(const FActiveHitWindow& Window) const
{
	const AADCharacterBase* OwnerCharacter = GetOwnerCharacter();
	const UADCombatComponent* CombatComponent = OwnerCharacter != nullptr ? OwnerCharacter->GetCombatComponent() : nullptr;
	return OwnerCharacter != nullptr && !OwnerCharacter->IsDead() && CombatComponent != nullptr
		&& CombatComponent->IsCurrentActionContext(
			Window.SourceContext.SourceActionTag,
			Window.SourceContext.SourceActionSerial);
}

bool UADHitDetectionComponent::InitializeVolumeState(FActiveHitWindow& Window, const int32 VolumeIndex)
{
	UADHitDetectionProfile* Profile = Window.Profile.Get();
	if (Profile == nullptr || !Profile->Volumes.IsValidIndex(VolumeIndex) || !Window.VolumeStates.IsValidIndex(VolumeIndex))
	{
		return false;
	}

	FActiveVolumeState& State = Window.VolumeStates[VolumeIndex];
	const FADHitVolumeDefinition& Definition = Profile->Volumes[VolumeIndex];
	AADCharacterBase* OwnerCharacter = GetOwnerCharacter();

	switch (Definition.AnchorMode)
	{
	case EADHitAnchorMode::MeshBoneOrSocketFollow:
		{
			FTransform IgnoredTransform;
			if (!ResolveNamedMeshTransform(Window, Definition.AnchorName, IgnoredTransform))
			{
				State.bEnabled = false;
				UE_LOG(LogActionDemo, Warning,
					TEXT("[ActionDemo] Hit volume disabled: missing mesh anchor. Profile=%s Volume=%d Anchor=%s"),
					*GetNameSafe(Profile), VolumeIndex, *Definition.AnchorName.ToString());
				return false;
			}
		}
		break;
	case EADHitAnchorMode::MeshSegmentFollow:
		{
			FTransform IgnoredStart;
			FTransform IgnoredEnd;
			if (!ResolveNamedMeshTransform(Window, Definition.AnchorName, IgnoredStart)
				|| !ResolveNamedMeshTransform(Window, Definition.SecondaryAnchorName, IgnoredEnd))
			{
				State.bEnabled = false;
				UE_LOG(LogActionDemo, Warning,
					TEXT("[ActionDemo] Hit volume disabled: missing segment anchor. Profile=%s Volume=%d Start=%s End=%s"),
					*GetNameSafe(Profile), VolumeIndex, *Definition.AnchorName.ToString(), *Definition.SecondaryAnchorName.ToString());
				return false;
			}
		}
		break;
	case EADHitAnchorMode::OwnerWorldSnapshot:
		State.SnapshotAnchorTransform = OwnerCharacter != nullptr ? OwnerCharacter->GetActorTransform() : FTransform::Identity;
		break;
	case EADHitAnchorMode::LockedTargetWorldSnapshot:
		// 自由镜头挥空是合法输入。只禁用依赖目标的体积，不改变其他体积或冻结目标。
		if (!Window.SourceContext.AttackTargetCharacter.IsValid() || Window.SourceContext.AttackTargetCharacter->IsDead())
		{
			State.bEnabled = false;
			UE_LOG(
				LogActionDemo,
				Verbose,
				TEXT("[ActionDemo] Hit volume disabled: locked-target snapshot has no valid target. Profile=%s Volume=%d"),
				*GetNameSafe(Profile),
				VolumeIndex);
			return false;
		}
		State.SnapshotAnchorTransform = Window.SourceContext.AttackTargetCharacter->GetActorTransform();
		break;
	default:
		break;
	}

	return true;
}

bool UADHitDetectionComponent::ResolveVolumeShape(
	const FActiveHitWindow& Window,
	const int32 VolumeIndex,
	FResolvedHitShape& OutShape) const
{
	const UADHitDetectionProfile* Profile = Window.Profile.Get();
	if (Profile == nullptr || !Profile->Volumes.IsValidIndex(VolumeIndex) || !Window.VolumeStates.IsValidIndex(VolumeIndex)
		|| !Window.VolumeStates[VolumeIndex].bEnabled)
	{
		return false;
	}

	const AADCharacterBase* OwnerCharacter = GetOwnerCharacter();
	if (!OwnerCharacter) return false;
	return FADHitGeometry::Resolve(Profile->Volumes[VolumeIndex], OwnerCharacter->GetActorTransform(),
		Window.VolumeStates[VolumeIndex].SnapshotAnchorTransform,
		[&](FName Name, FTransform& Transform) { return ResolveNamedMeshTransform(Window, Name, Transform); }, OutShape);
}

bool UADHitDetectionComponent::ResolveNamedMeshTransform(
	const FActiveHitWindow& Window,
	const FName Name,
	FTransform& OutTransform) const
{
	USkeletalMeshComponent* MeshComponent = Window.SourceMeshComponent.Get();
	if (MeshComponent == nullptr || Name.IsNone()
		|| (!MeshComponent->DoesSocketExist(Name) && MeshComponent->GetBoneIndex(Name) == INDEX_NONE))
	{
		return false;
	}
	OutTransform = MeshComponent->GetSocketTransform(Name, RTS_World);
	return true;
}

void UADHitDetectionComponent::EvaluateWindow(const int32 NotifyInstanceID, FActiveHitWindow& Window)
{
	// 一次采样先收集所有体积，再按体积和子步顺序提交。首个命中回调就可能重开相同 ID，
	// 之后只能凭完整窗口身份提交，不能再访问传入的 TMap 元素。
	const FADHitWindowIdentity Identity = Window.Identity;
	TArray<FVolumeHit> Contacts;
	for (int32 Index = 0; Index < Window.VolumeStates.Num(); ++Index)
	{
		SweepVolume(NotifyInstanceID, Window, Index, Contacts);
	}

	for (const FVolumeHit& Contact : Contacts)
	{
		const FActiveHitWindow* Current = ActiveWindows.Find(NotifyInstanceID);
		if (!Current || Current->Identity != Identity) return;
		ProcessHitResult(NotifyInstanceID, Contact.Hit.GetActor(), Contact.Hit, Contact.Probe, Contact.VisibilityOrigin);
	}
}

void UADHitDetectionComponent::SweepVolume(
	const int32 NotifyInstanceID,
	FActiveHitWindow& Window,
	const int32 VolumeIndex,
	TArray<FVolumeHit>& OutHits)
{
	FResolvedHitShape CurrentShape;
	if (!ResolveVolumeShape(Window, VolumeIndex, CurrentShape))
	{
		return;
	}

	FActiveVolumeState& State = Window.VolumeStates[VolumeIndex];
	const FResolvedHitShape& PreviousShape = State.bHasPreviousPose ? State.PreviousShape : CurrentShape;

	const FADHitVolumeDefinition& Definition = Window.Profile->Volumes[VolumeIndex];
	int32 RequiredSteps;
	const int32 SubstepCount = FADHitGeometry::CalculateSamplingSubsteps(
		Definition, PreviousShape, CurrentShape, *Window.Profile, RequiredSteps);
	if (RequiredSteps > SubstepCount && !State.bClampWarningEmitted)
	{
		State.bClampWarningEmitted = true;
		UE_LOG(LogActionDemo, Warning,
			TEXT("[ActionDemo] Hit sampling clamped. Profile=%s NotifyID=%d Action=%s Serial=%d Volume=%d Required=%d Max=%d"),
			*GetNameSafe(Window.Profile.Get()), NotifyInstanceID, *Window.SourceContext.SourceActionTag.ToString(),
			Window.SourceContext.SourceActionSerial, VolumeIndex, RequiredSteps, SubstepCount);
	}

	// 遮挡从接触时的攻击者出发。刀刃和目标快照体积可能已经越过墙体。
	const FVector OwnerEnd = GetOwner()->GetActorLocation();
	const FVector OwnerStart = State.bHasPreviousPose ? State.PreviousOwnerLocation : OwnerEnd;
	State.PreviousOwnerLocation = OwnerEnd;
	FVector SegmentStart = PreviousShape.Transform.GetLocation();
	FVector SegmentOwnerStart = OwnerStart;
	for (int32 SubstepIndex = 1; SubstepIndex <= SubstepCount; ++SubstepIndex)
	{
		const float Alpha = static_cast<float>(SubstepIndex) / SubstepCount;
		const FResolvedHitShape SegmentEnd = FADHitGeometry::Interpolate(PreviousShape, CurrentShape, Alpha);
		const FVector SegmentOwnerEnd = FMath::Lerp(OwnerStart, OwnerEnd, Alpha);
		ExecuteShapeSweep(Window, Definition, SegmentStart, SegmentEnd, SegmentOwnerStart, SegmentOwnerEnd, OutHits);
		SegmentStart = SegmentEnd.Transform.GetLocation();
		SegmentOwnerStart = SegmentOwnerEnd;
	}

	State.PreviousShape = CurrentShape;
	State.bHasPreviousPose = true;
}

void UADHitDetectionComponent::ExecuteShapeSweep(
	const FActiveHitWindow& Window,
	const FADHitVolumeDefinition& Definition,
	const FVector& StartLocation,
	const FResolvedHitShape& SegmentEnd,
	const FVector& OwnerStart,
	const FVector& OwnerEnd,
	TArray<FVolumeHit>& OutHitResults) const
{
	UWorld* World = GetWorld();
	AADCharacterBase* OwnerCharacter = GetOwnerCharacter();
	if (!World || !OwnerCharacter)
	{
		return;
	}

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ADHitDetectionSweep), false, OwnerCharacter);
	TArray<FHitResult> SegmentHits;
	World->SweepMultiByChannel(
		SegmentHits,
		StartLocation,
		SegmentEnd.Transform.GetLocation(),
		SegmentEnd.Transform.GetRotation(),
		Window.Profile->TraceChannel.GetValue(),
		FADHitGeometry::MakeShape(Definition, SegmentEnd),
		QueryParams);
	for (FHitResult& Hit : SegmentHits)
	{
		AActor* Target = Hit.GetActor();
		if (!Target || Window.HitActors.Contains(TObjectKey<AActor>(Target)))
		{
			continue;
		}
		FVolumeHit& Contact = OutHitResults.AddDefaulted_GetRef();
		if (Hit.bStartPenetrating)
		{
			Contact.Probe = FADHitGeometry::OverlapProbe(Definition.Shape, SegmentEnd,
				StartLocation, Target->GetActorLocation());
		}
		Contact.VisibilityOrigin = FMath::Lerp(OwnerStart, OwnerEnd, Hit.Time);
		Contact.Hit = MoveTemp(Hit);
	}

	const int32 DebugLevel = CVarADHitDetectionDebug.GetValueOnGameThread();
	if (DebugLevel <= 0)
	{
		return;
	}

	const FColor DebugColor = DebugLevel >= 2 ? FColor::Orange : FColor::Red;
	switch (Definition.Shape)
	{
	case EADHitVolumeShape::Sphere:
		DrawDebugSphere(World, SegmentEnd.Transform.GetLocation(), SegmentEnd.SphereRadius, 16, DebugColor, false, 0.08f);
		break;
	case EADHitVolumeShape::Capsule:
		DrawDebugCapsule(World, SegmentEnd.Transform.GetLocation(), SegmentEnd.CapsuleHalfHeight, SegmentEnd.CapsuleRadius,
			SegmentEnd.Transform.GetRotation(), DebugColor, false, 0.08f);
		break;
	case EADHitVolumeShape::Box:
		DrawDebugBox(World, SegmentEnd.Transform.GetLocation(), SegmentEnd.HalfExtent, SegmentEnd.Transform.GetRotation(),
			DebugColor, false, 0.08f);
		break;
	}
	if (DebugLevel >= 2)
	{
		DrawDebugLine(World, StartLocation, SegmentEnd.Transform.GetLocation(), FColor::Yellow,
			false, 0.08f, 0, 1.0f);
	}
}

bool UADHitDetectionComponent::IsCandidateObstructed(
	const FActiveHitWindow& Window,
	const AADCharacterBase* TargetCharacter,
	const FVector& QueryOrigin) const
{
	const UADHitDetectionProfile* Profile = Window.Profile.Get();
	UWorld* World = GetWorld();
	AADCharacterBase* OwnerCharacter = GetOwnerCharacter();
	if (Profile == nullptr || !Profile->bRequireLineOfSight || World == nullptr || OwnerCharacter == nullptr || TargetCharacter == nullptr)
	{
		return false;
	}

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ADHitDetectionObstruction), false, OwnerCharacter);
	QueryParams.AddIgnoredActor(OwnerCharacter);
	QueryParams.AddIgnoredActor(TargetCharacter);
	return World->LineTraceTestByChannel(QueryOrigin, TargetCharacter->GetActorLocation(), ECC_Visibility, QueryParams);
}

bool UADHitDetectionComponent::ProcessHitResult(
	const int32 NotifyInstanceID,
	AActor* ExplicitHitActor,
	const FHitResult& HitResult,
	const FVector& Probe,
	const FVector& VisibilityOrigin,
	bool bFromSweep)
{
	FActiveHitWindow* Window = ActiveWindows.Find(NotifyInstanceID);
	AADCharacterBase* OwnerCharacter = GetOwnerCharacter();
	AADCharacterBase* TargetCharacter = Cast<AADCharacterBase>(ExplicitHitActor != nullptr ? ExplicitHitActor : HitResult.GetActor());
	if (Window == nullptr || OwnerCharacter == nullptr || TargetCharacter == nullptr || TargetCharacter == OwnerCharacter
		|| OwnerCharacter->IsDead() || TargetCharacter->IsDead() || !IsWindowContextCurrent(*Window))
	{
		return false;
	}

	const TObjectKey<AActor> TargetKey(TargetCharacter);
	if (Window->HitActors.Contains(TargetKey))
	{
		return false;
	}

	if (IsCandidateObstructed(*Window, TargetCharacter, VisibilityOrigin))
	{
		return false;
	}

	Window->HitActors.Add(TargetKey);
	if (TargetCharacter->GetDefenseComponent()->IsSuppressed(OwnerCharacter, Window->Identity)) return true;
	const FADHitSourceContext SourceContext = Window->SourceContext;

	FADCombatHitEventData HitData;
	HitData.WindowIdentity = Window->Identity;
	HitData.InstigatorCharacter = OwnerCharacter;
	HitData.TargetCharacter = TargetCharacter;
	HitData.SourceActionTag = SourceContext.SourceActionTag;
	HitData.SourceActionSerial = SourceContext.SourceActionSerial;
	HitData.HitEventTag = SourceContext.HitEventTag;
	HitData.DamageEffectClass = SourceContext.DamageEffectClass;
	HitData.DamageScale = SourceContext.DamageScale;
	HitData.TargetReaction = SourceContext.TargetReaction;
	HitData.HitStop = SourceContext.HitStop;
	HitData.CombatAudioProfile = SourceContext.CombatAudioProfile;
	HitData.CombatVFXProfile = SourceContext.CombatVFXProfile;
	HitData.ImpactStrength = SourceContext.ImpactStrength;
	HitData.HitResult = HitResult;
	HitData.HitLocation = HitResult.ImpactPoint;
	HitData.HitNormal = HitResult.ImpactNormal.IsNearlyZero() ? FVector::UpVector : HitResult.ImpactNormal;
	if (!bFromSweep || HitResult.bStartPenetrating)
	{
		// 对非胶囊碰撞优先使用实际碰撞面的最近点。查询点在体内时返回 0，回退到解析胶囊面。
		const UPrimitiveComponent* Body = HitResult.GetComponent();
		const UCapsuleComponent* Capsule = TargetCharacter->GetCapsuleComponent();
		FVector Closest;
		if (Body && Body != Capsule && Body->GetClosestPointOnCollision(Probe, Closest, HitResult.BoneName) > UE_KINDA_SMALL_NUMBER)
		{
			HitData.HitLocation = Closest;
			HitData.HitNormal = (Probe - Closest).GetSafeNormal();
		}
		else if (Capsule)
		{
			FADHitGeometry::ResolveCapsuleContact(*Capsule, Probe, OwnerCharacter->GetActorLocation(),
				HitData.HitLocation, HitData.HitNormal);
		}
	}
	HitData.HitDirection = (TargetCharacter->GetActorLocation() - OwnerCharacter->GetActorLocation()).GetSafeNormal();
	HitData.bHitLockedTarget = SourceContext.AttackTargetCharacter.Get() == TargetCharacter;

	UE_LOG(
		LogActionDemo,
		Log,
		TEXT("[ActionDemo] Hit confirmed. Profile=%s NotifyID=%d Source=%s Target=%s Action=%s Serial=%d Event=%s"),
		*GetNameSafe(Window->Profile.Get()), NotifyInstanceID, *OwnerCharacter->GetName(), *TargetCharacter->GetName(),
		*HitData.SourceActionTag.ToString(), HitData.SourceActionSerial, *HitData.HitEventTag.ToString());

	if (CVarADHitDetectionDebug.GetValueOnGameThread() >= 2 && GetWorld() != nullptr)
	{
		DrawDebugPoint(GetWorld(), HitData.HitLocation, 14.0f, FColor::Green, false, 0.5f);
	}

	OnHitConfirmed.Broadcast(HitData);
	if (UADCombatComponent* CombatComponent = OwnerCharacter->GetCombatComponent())
	{
		CombatComponent->HandleHitConfirmed(HitData);
	}
	return true;
}

void UADHitDetectionComponent::SpawnWindowProjectile(const int32 NotifyInstanceID)
{
	FActiveHitWindow* Window = ActiveWindows.Find(NotifyInstanceID);
	UADHitDetectionProfile* Profile = Window != nullptr ? Window->Profile.Get() : nullptr;
	UWorld* World = GetWorld();
	if (Window == nullptr || Profile == nullptr || Profile->ProjectileClass == nullptr || World == nullptr)
	{
		UE_LOG(LogActionDemo, Warning, TEXT("[ActionDemo] Projectile hit window skipped: invalid profile projectile configuration."));
		return;
	}

	FTransform SpawnAnchor = GetOwnerCharacter() != nullptr ? GetOwnerCharacter()->GetActorTransform() : FTransform::Identity;
	if (!Profile->ProjectileSpawnAnchorName.IsNone()
		&& !ResolveNamedMeshTransform(*Window, Profile->ProjectileSpawnAnchorName, SpawnAnchor))
	{
		UE_LOG(LogActionDemo, Warning, TEXT("[ActionDemo] Projectile hit window skipped: missing spawn anchor. Profile=%s Anchor=%s"),
			*GetNameSafe(Profile), *Profile->ProjectileSpawnAnchorName.ToString());
		return;
	}

	const FTransform SpawnTransform = Profile->ProjectileSpawnOffset * SpawnAnchor;
	const FADHitWindowIdentity Identity = Window->Identity;
	AADCombatProjectile* Projectile = World->SpawnActorDeferred<AADCombatProjectile>(
		Profile->ProjectileClass,
		SpawnTransform,
		GetOwnerCharacter(),
		GetOwnerCharacter(),
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!IsValid(Projectile))
	{
		return;
	}

	// SpawnActorDeferred 与 FinishSpawning 都可同步触发回调，不能跨回调持有 TMap 内的地址。
	Window = ActiveWindows.Find(NotifyInstanceID);
	if (!Window || Window->Identity != Identity || Window->Projectile.IsValid())
	{
		Projectile->Destroy();
		return;
	}
	Window->Projectile = Projectile;
	Projectile->InitializeProjectile(this, NotifyInstanceID, Window->SourceContext);
	Projectile->FinishSpawning(SpawnTransform);
}

void UADHitDetectionComponent::EndHitWindowInternal(const int32 NotifyInstanceID)
{
	FActiveHitWindow Window;
	if (ActiveWindows.RemoveAndCopyValue(NotifyInstanceID, Window))
	{
		ReleaseHitWindow(NotifyInstanceID, Window);
	}
}

void UADHitDetectionComponent::ReleaseHitWindow(int32 NotifyInstanceID, const FActiveHitWindow& Window)
{
	UE_LOG(
		LogActionDemo,
		Log,
		TEXT("[ActionDemo] Hit window end. Profile=%s NotifyID=%d Action=%s Serial=%d"),
		*GetNameSafe(Window.Profile.Get()), NotifyInstanceID, *Window.SourceContext.SourceActionTag.ToString(),
		Window.SourceContext.SourceActionSerial);
	if (auto* Character = GetOwnerCharacter())
	{
		Character->GetAttackPredictionComponent()->EndWindow(Window.Identity);
	}
	if (auto* Projectile = Window.Projectile.Get())
	{
		Projectile->Destroy();
	}
}

bool UADHitDetectionComponent::HasHitTarget(const FADHitWindowIdentity& Id, AActor* Target) const
{
	for (const auto& Pair : ActiveWindows)
	{
		if (Pair.Value.Identity == Id) return Pair.Value.HitActors.Contains(TObjectKey<AActor>(Target));
	}
	return false;
}

bool UADHitDetectionComponent::GetPredictionSnapshot(const FADHitWindowIdentity& Id, int32 VolumeIndex, FTransform& Out) const
{
	for (const auto& Pair : ActiveWindows)
	{
		const FActiveHitWindow& Window = Pair.Value;
		if (Window.Identity != Id) continue;
		if (!Window.VolumeStates.IsValidIndex(VolumeIndex) || !Window.VolumeStates[VolumeIndex].bEnabled) return false;
		Out = Window.VolumeStates[VolumeIndex].SnapshotAnchorTransform;
		return true;
	}
	return false;
}
