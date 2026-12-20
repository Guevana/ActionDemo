#include "Components/Combat/ADAttackPredictionComponent.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Components/Combat/ADHitDetectionComponent.h"
#include "Components/Combat/ADHitGeometry.h"
#include "Character/Base/ADCharacterBase.h"
#include "Algo/BinarySearch.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "DrawDebugHelpers.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<int32> ADPredictionDebug(TEXT("ad.Prediction.Debug"), 0, TEXT("Draw queried trajectories and impact time"), ECVF_Cheat);

UADAttackPredictionComponent::UADAttackPredictionComponent() { PrimaryComponentTick.bCanEverTick = false; }
void UADAttackPredictionComponent::BeginAttack(UADAttackPredictionData* Data, int32 Serial)
{
	ResetPrediction();
	ActiveData = Data;
	ActionSerial = Serial;
	bDataCurrent = Data && Data->IsCurrent();
}
void UADAttackPredictionComponent::ResetPrediction()
{
	ActiveData = nullptr; ActionSerial = INDEX_NONE; bDataCurrent = false; Occurrences.Reset(); OpenWindows.Reset();
}
void UADAttackPredictionComponent::EndPlay(const EEndPlayReason::Type Reason) { ResetPrediction(); Super::EndPlay(Reason); }
bool UADAttackPredictionComponent::IsAttackCurrent(int32 Serial) const
{
	const auto* Character = Cast<AADCharacterBase>(GetOwner());
	return Character && !Character->IsDead() && Serial != INDEX_NONE && Serial == ActionSerial
		&& Character->GetCombatComponent()->GetCombatSnapshot().CurrentActionSerial == Serial;
}
FADHitWindowIdentity UADAttackPredictionComponent::BeginWindow(UAnimNotifyState* Notify, int32 Serial)
{
	FADHitWindowIdentity Id;
	if (Notify && Serial == ActionSerial)
	{
		Id.ActionSerial = Serial; Id.Notify = Notify; Id.Occurrence = ++Occurrences.FindOrAdd(Notify);
		OpenWindows.Add(Id);
	}
	return Id;
}
void UADAttackPredictionComponent::EndWindow(const FADHitWindowIdentity& Window) { OpenWindows.Remove(Window); }
bool UADAttackPredictionComponent::IsWindowLive(const FADHitWindowIdentity& Window) const
{
	if (!IsAttackCurrent(Window.ActionSerial) || !Window.IsValid()) return false;
	return OpenWindows.Contains(Window) || Window.Occurrence > Occurrences.FindRef(Window.Notify);
}

int32 UADAttackPredictionComponent::Query(AADCharacterBase* Target, float Horizon, TArray<FADPredictedHit>& Hits, FString& Reason) const
{
	AADCharacterBase* Source = Cast<AADCharacterBase>(GetOwner());
	if (!IsValid(Source) || !IsValid(Target) || Source == Target || Target->IsDead() || Source->GetWorld() != Target->GetWorld()
		|| !IsAttackCurrent(ActionSerial)) return 0;
	if (!ActiveData || !bDataCurrent) { Reason = TEXT("Missing, stale or unsupported prediction data"); return 0; }
	UAnimMontage* Montage = ActiveData->Montage;
	UAnimInstance* Anim = Source->GetMesh()->GetAnimInstance();
	FAnimMontageInstance* Instance = Anim ? Anim->GetActiveInstanceForMontage(Montage) : nullptr;
	if (!Instance || !Instance->IsPlaying()
		|| !Source->GetCombatComponent()->IsCurrentActionPlayback(Montage, Instance->GetInstanceID()))
	{
		Reason = TEXT("Attack animation is not playing for this action");
		return 0;
	}
	const float Rate = Instance->GetPlayRate() * Montage->RateScale * Source->CustomTimeDilation;
	if (!FMath::IsFinite(Rate) || Rate <= SMALL_NUMBER || GetWorld()->IsPaused()) return 0;
	float Position = Instance->GetPosition();
	// Montage 使用 float，累计的游戏秒保留双精度。慢放下逐步舍入会让末端停在开窗之前。
	double Elapsed = 0.;
	FTransform Owner = Source->GetActorTransform();
	// 根运动仍受真实角色胶囊的阻挡约束。否则后续采样会把攻击者推过墙，再从墙后发起视线判断。
	const UCapsuleComponent* Capsule = Source->GetCapsuleComponent();
	const bool bCheckMovement = Capsule && Capsule->IsQueryCollisionEnabled();
	FCollisionQueryParams MovementParams(SCENE_QUERY_STAT(ADPredictionMovement), false, Source);
	FCollisionResponseParams MovementResponses;
	if (bCheckMovement)
	{
		Capsule->InitSweepCollisionParams(MovementParams, MovementResponses);
	}

	const FQuat MeshRotation = Source->GetMesh()->GetRelativeRotation().Quaternion();
	const FCollisionQueryParams HitParams(SCENE_QUERY_STAT(ADAttackPrediction), false, Source);
	FCollisionQueryParams SightParams = HitParams;
	SightParams.AddIgnoredActor(Target);
	const UADHitDetectionComponent* Detection = Source->GetHitDetectionComponent();
	TArray<FHitResult> Contacts;
	TMap<TObjectKey<UAnimNotifyState>, int32> Counts = Occurrences;
	TMap<TObjectKey<UAnimNotifyState>, FADHitWindowIdentity> SimOpen;
	TMap<TObjectKey<UAnimNotifyState>, FTransform> Snapshots;
	for (const auto& Id : OpenWindows) SimOpen.Add(Id.Notify, Id);
	// 查询不推进 Mesh、通知或真实命中窗口；只推进局部副本。
	int32 Steps = 0;
	while (Steps < 4096 && Elapsed <= Horizon)
	{
		++Steps;
		const int32 Section = Montage->GetSectionIndexFromPosition(Position);
		if (Section == INDEX_NONE) break;
		float SectionStart = 0, SectionEnd = 0;
		Montage->GetSectionStartAndEndTime(Section, SectionStart, SectionEnd);
		const double StepDuration = FMath::Min(1. / UADAttackPredictionData::BaseSampleRate, Horizon - Elapsed);
		float Next = FMath::Min(static_cast<float>(Position + StepDuration * Rate), SectionEnd);
		for (const auto& W : ActiveData->Windows)
		{
			if (W.Start > Position + SMALL_NUMBER) Next = FMath::Min(Next, W.Start);
			if (W.End > Position + SMALL_NUMBER) Next = FMath::Min(Next, W.End);
			if (Position >= W.Start && Position < W.End)
			{
				// 不跳过高速区间额外烘焙的姿态，保留查询的真实游戏时间上限。
				const int32 Index = Algo::UpperBoundBy(W.Samples, Position, &FADAttackTrajectorySample::Time);
				if (W.Samples.IsValidIndex(Index)) Next = FMath::Min(Next, W.Samples[Index].Time);
			}
		}
		const double Delta = (static_cast<double>(Next) - Position) / Rate;
		const double NextElapsed = FMath::Min(static_cast<double>(Horizon), Elapsed + Delta);
		FTransform NextOwner = Owner;
		const FTransform Root = Montage->ExtractRootMotionFromTrackRange(Position, Next, FAnimExtractContext());
		FVector Move = Owner.GetRotation().RotateVector(MeshRotation.RotateVector(Root.GetTranslation()));
		if (bCheckMovement && !Move.IsNearlyZero())
		{
			FHitResult Block;
			if (GetWorld()->SweepSingleByChannel(Block, Owner.GetLocation(), Owner.GetLocation() + Move,
				Owner.GetRotation(), Capsule->GetCollisionObjectType(), Capsule->GetCollisionShape(), MovementParams, MovementResponses))
			{
				// 只约束本步路径，不写入 CharacterMovement，不沿墙模拟完整导航。
				if (!Block.bStartPenetrating || FVector::DotProduct(Move, Block.Normal) < 0.)
				{
					Move *= Block.Time;
				}
			}
		}
		NextOwner.AddToTranslation(Move);
		NextOwner.SetRotation((Owner.GetRotation() * MeshRotation * Root.GetRotation() * MeshRotation.Inverse()).GetNormalized());
		bool bWindowPending = false;
		for (const auto& W : ActiveData->Windows)
		{
			if (!W.Profile || W.Samples.IsEmpty() || Position >= W.End) continue;
			if (Position < W.Start - SMALL_NUMBER)
			{
				bWindowPending = true;
				continue;
			}
			FADHitWindowIdentity* Id = SimOpen.Find(Montage->Notifies[W.NotifyIndex].NotifyStateClass);
			if (!Id)
			{
				FADHitWindowIdentity NewId; NewId.ActionSerial = ActionSerial; NewId.Notify = Montage->Notifies[W.NotifyIndex].NotifyStateClass;
				NewId.Occurrence = ++Counts.FindOrAdd(Montage->Notifies[W.NotifyIndex].NotifyStateClass); Id = &SimOpen.Add(Montage->Notifies[W.NotifyIndex].NotifyStateClass, NewId);
				Snapshots.Add(Montage->Notifies[W.NotifyIndex].NotifyStateClass, Owner);
			}
			if (Detection->HasHitTarget(*Id, Target)) continue;
			if (Hits.ContainsByPredicate([&](const FADPredictedHit& H){ return H.Source == Source && H.Window == *Id; })) continue;
			const int32 HitsBeforeWindow = Hits.Num();
			const FTransform* SimulatedSnapshot = Snapshots.Find(Id->Notify);
			for (int32 V = 0; V < W.Profile->Volumes.Num(); ++V)
			{
				const auto& Def = W.Profile->Volumes[V];
				// 真实已开窗口以开窗时的体积状态为准。定位目标消失不会移除已冻结的范围，
				// 后续补选目标也不能启用开窗时已经禁用的体积。
				FTransform Snapshot;
				if (!SimulatedSnapshot)
				{
					if (!Detection->GetPredictionSnapshot(*Id, V, Snapshot)) continue;
				}
				else if (Def.AnchorMode == EADHitAnchorMode::LockedTargetWorldSnapshot)
				{
					const auto* AttackTarget = Source->GetCombatComponent()->GetCurrentActionTargetCharacter();
					if (!AttackTarget || AttackTarget->IsDead()) continue;
					Snapshot = AttackTarget->GetActorTransform();
				}
				else
				{
					Snapshot = *SimulatedSnapshot;
				}
				auto Resolve = [&](float Time, const FTransform& ActorTransform, FADResolvedHitShape& Out)
				{
					return FADHitGeometry::Resolve(Def, ActorTransform, Snapshot, [&](FName Name, FTransform& OutAnchor)
					{
						if (!W.SampleAnchor(Time, V, Name != Def.AnchorName, OutAnchor)) return false;
						OutAnchor = OutAnchor * Source->GetMesh()->GetRelativeTransform() * ActorTransform;
						return true;
					}, Out);
				};
				FADResolvedHitShape A, B;
				if (!Resolve(Position, Owner, A) || !Resolve(Next, NextOwner, B)) continue;
				// 以挂点轨迹和最大偏心量包围整段圆弧，避免在子步检测前剔除弧线外缘的目标。
				const double Reach = FMath::Max(FADHitGeometry::Reach(Def, A), FADHitGeometry::Reach(Def, B))
					+ FMath::Max(A.CenterOffset.Size(), B.CenterOffset.Size()) + Target->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
				if (FMath::PointDistToSegmentSquared(Target->GetActorLocation(), A.GetAnchorLocation(), B.GetAnchorLocation()) > FMath::Square(Reach)) continue;
				int32 RequiredSteps;
				const int32 Substeps = FADHitGeometry::CalculateSamplingSubsteps(Def, A, B, *W.Profile, RequiredSteps);
				FVector SegmentStart = A.Transform.GetLocation();
				for (int32 Sub = 1; Sub <= Substeps; ++Sub)
				{
					const FADResolvedHitShape Shape = FADHitGeometry::Interpolate(A, B, float(Sub) / Substeps);
					const FVector From = SegmentStart;
					SegmentStart = Shape.Transform.GetLocation();
					Contacts.Reset();
					GetWorld()->SweepMultiByChannel(Contacts, From, Shape.Transform.GetLocation(), Shape.Transform.GetRotation(), W.Profile->TraceChannel, FADHitGeometry::MakeShape(Def, Shape), HitParams);
					const FHitResult* Contact = Contacts.FindByPredicate([&](const FHitResult& H){ return H.GetActor() == Target; });
					if (ADPredictionDebug.GetValueOnGameThread()) DrawDebugLine(GetWorld(), From, Shape.Transform.GetLocation(), FColor::Cyan, false, .5f);
					if (!Contact) continue;
					const float HitAlpha = (float(Sub - 1) + Contact->Time) / Substeps;
					const FVector AttackOrigin = FMath::Lerp(Owner.GetLocation(), NextOwner.GetLocation(), HitAlpha);
					if (W.Profile->bRequireLineOfSight && GetWorld()->LineTraceTestByChannel(
						AttackOrigin, Target->GetActorLocation(), ECC_Visibility, SightParams)) continue;
					FADPredictedHit Hit;
					Hit.Source = Source;
					Hit.Window = *Id;
					Hit.TimeToImpact = static_cast<float>(FMath::Min(NextElapsed, Elapsed + Delta * HitAlpha));
					Hit.Location = Contact->ImpactPoint;
					Hits.Add(Hit);
					if (ADPredictionDebug.GetValueOnGameThread()) DrawDebugString(GetWorld(), Target->GetActorLocation(), FString::Printf(TEXT("Impact %.3fs"), Hit.TimeToImpact), nullptr, FColor::Green, .5f);
					break;
				}
				if (Hits.Num() != HitsBeforeWindow) break;
			}
			bWindowPending |= Hits.Num() == HitsBeforeWindow && Next < W.End;
		}
		// 末端可能刚好打开窗口，仍需上面的一次原位检测。剩余步长不足以推进浮点时间时立即收尾。
		// 只有末段可在全部窗口结束或已命中后提前退出，后继 Section 仍可能有新的通知轮次。
		if (NextElapsed <= Elapsed || (!bWindowPending && Instance->GetNextSectionID(Section) == INDEX_NONE))
		{
			break;
		}
		for (const auto& W : ActiveData->Windows) if (Next >= W.End) SimOpen.Remove(Montage->Notifies[W.NotifyIndex].NotifyStateClass);
		Elapsed = NextElapsed;
		Owner = NextOwner;
		Position = Next;
		if (Position >= SectionEnd - SMALL_NUMBER)
		{
			const int32 NextSection = Instance->GetNextSectionID(Section);
			if (NextSection == INDEX_NONE) break;
			float UnusedEnd = 0;
			Montage->GetSectionStartAndEndTime(NextSection, Position, UnusedEnd);
			SimOpen.Reset();
		}
	}
	return Steps;
}
