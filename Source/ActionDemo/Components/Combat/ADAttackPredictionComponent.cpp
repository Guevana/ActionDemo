#include "Components/Combat/ADAttackPredictionComponent.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Components/Combat/ADHitDetectionComponent.h"
#include "Components/Combat/ADHitGeometry.h"
#include "Character/Base/ADCharacterBase.h"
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

void UADAttackPredictionComponent::Query(AADCharacterBase* Target, float Horizon, TArray<FADPredictedHit>& Hits, FString& Reason) const
{
	AADCharacterBase* Source = Cast<AADCharacterBase>(GetOwner());
	if (!Source || !Target || Source == Target || Target->IsDead() || !IsAttackCurrent(ActionSerial)) return;
	if (!ActiveData || !bDataCurrent) { Reason = TEXT("Missing, stale or unsupported prediction data"); return; }
	UAnimMontage* Montage = ActiveData->Montage;
	UAnimInstance* Anim = Source->GetMesh()->GetAnimInstance();
	FAnimMontageInstance* Instance = Anim ? Anim->GetActiveInstanceForMontage(Montage) : nullptr;
	if (!Instance || !Instance->IsPlaying()) { Reason = TEXT("Attack animation is not playing"); return; }
	const float Rate = Instance->GetPlayRate() * Montage->RateScale * Source->CustomTimeDilation;
	if (Rate <= SMALL_NUMBER || GetWorld()->IsPaused()) return;
	float Position = Instance->GetPosition(), Elapsed = 0;
	FTransform Owner = Source->GetActorTransform();
	TMap<TObjectKey<UAnimNotifyState>, int32> Counts = Occurrences;
	TMap<TObjectKey<UAnimNotifyState>, FADHitWindowIdentity> SimOpen;
	TMap<TObjectKey<UAnimNotifyState>, FTransform> Snapshots;
	for (const auto& Id : OpenWindows) SimOpen.Add(Id.Notify, Id);
	// 查询不推进 Mesh、通知或真实命中窗口；只推进局部副本。
	for (int32 Step = 0; Step < 4096 && Elapsed <= Horizon; ++Step)
	{
		const int32 Section = Montage->GetSectionIndexFromPosition(Position);
		if (Section == INDEX_NONE) break;
		float SectionStart = 0, SectionEnd = 0;
		Montage->GetSectionStartAndEndTime(Section, SectionStart, SectionEnd);
		float Delta = FMath::Min(1.f / 120.f, FMath::Max(0.f, Horizon - Elapsed));
		float Next = FMath::Min(Position + Delta * Rate, SectionEnd);
		for (const auto& W : ActiveData->Windows)
		{
			if (W.Start > Position + SMALL_NUMBER) Next = FMath::Min(Next, W.Start);
			if (W.End > Position + SMALL_NUMBER) Next = FMath::Min(Next, W.End);
		}
		Delta = (Next - Position) / Rate;
		FTransform NextOwner = Owner;
		const FTransform Root = Montage->ExtractRootMotionFromTrackRange(Position, Next, FAnimExtractContext());
		const FQuat MeshRotation = Source->GetMesh()->GetRelativeRotation().Quaternion();
		NextOwner.AddToTranslation(Owner.GetRotation().RotateVector(MeshRotation.RotateVector(Root.GetTranslation())));
		NextOwner.SetRotation((Owner.GetRotation() * MeshRotation * Root.GetRotation() * MeshRotation.Inverse()).GetNormalized());
		for (const auto& W : ActiveData->Windows)
		{
			if (!W.Profile || W.Samples.IsEmpty() || Position < W.Start - SMALL_NUMBER || Position >= W.End) continue;
			FADHitWindowIdentity* Id = SimOpen.Find(Montage->Notifies[W.NotifyIndex].NotifyStateClass);
			if (!Id)
			{
				FADHitWindowIdentity NewId; NewId.ActionSerial = ActionSerial; NewId.Notify = Montage->Notifies[W.NotifyIndex].NotifyStateClass;
				NewId.Occurrence = ++Counts.FindOrAdd(Montage->Notifies[W.NotifyIndex].NotifyStateClass); Id = &SimOpen.Add(Montage->Notifies[W.NotifyIndex].NotifyStateClass, NewId);
				Snapshots.Add(Montage->Notifies[W.NotifyIndex].NotifyStateClass, Owner);
			}
			if (Source->GetHitDetectionComponent()->HasHitTarget(*Id, Target)) continue;
			if (Hits.ContainsByPredicate([&](const FADPredictedHit& H){ return H.Source == Source && H.Window == *Id; })) continue;
			for (int32 V = 0; V < W.Profile->Volumes.Num(); ++V)
			{
				const auto& Def = W.Profile->Volumes[V];
				FTransform Snapshot = Snapshots.Contains(Montage->Notifies[W.NotifyIndex].NotifyStateClass) ? Snapshots[Montage->Notifies[W.NotifyIndex].NotifyStateClass] : Owner;
				if (Def.AnchorMode == EADHitAnchorMode::LockedTargetWorldSnapshot)
				{
					auto* AttackTarget = Source->GetCombatComponent()->GetCurrentActionTargetCharacter();
					if (!AttackTarget || AttackTarget->IsDead()) continue;
					Snapshot = AttackTarget->GetActorTransform();
				}
				Source->GetHitDetectionComponent()->GetPredictionSnapshot(*Id, V, Snapshot);
				auto Resolve = [&](float Time, const FTransform& ActorTransform, FADResolvedHitShape& Out)
				{
					int32 Upper = 0;
					while (Upper + 1 < W.Samples.Num() && W.Samples[Upper].Time < Time) ++Upper;
					const auto& B = W.Samples[Upper]; const auto& A = W.Samples[FMath::Max(0, Upper - 1)];
					const float Alpha = B.Time > A.Time ? FMath::Clamp((Time - A.Time) / (B.Time - A.Time), 0.f, 1.f) : 0;
					return FADHitGeometry::Resolve(Def, ActorTransform, Snapshot, [&](FName Name, FTransform& OutAnchor)
					{
						const auto& ArrA = Name == Def.AnchorName ? A.Anchors : A.SecondaryAnchors;
						const auto& ArrB = Name == Def.AnchorName ? B.Anchors : B.SecondaryAnchors;
						if (!ArrA.IsValidIndex(V) || !ArrB.IsValidIndex(V)) return false;
						OutAnchor.Blend(ArrA[V], ArrB[V], Alpha);
						OutAnchor = OutAnchor * Source->GetMesh()->GetRelativeTransform() * ActorTransform;
						return true;
					}, Out);
				};
				FADResolvedHitShape A, B;
				if (!Resolve(Position, Owner, A) || !Resolve(Next, NextOwner, B)) continue;
				const float Reach = FADHitGeometry::Reach(Def, B) + Target->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
				if (FMath::PointDistToSegmentSquared(Target->GetActorLocation(), A.Transform.GetLocation(), B.Transform.GetLocation()) > FMath::Square(Reach)) continue;
				bool Clamped = false;
				const int32 Substeps = UADHitDetectionComponent::CalculateSamplingSubsteps(
					FVector::Distance(A.Transform.GetLocation(), B.Transform.GetLocation()), A.Transform.GetRotation().AngularDistance(B.Transform.GetRotation()),
					FADHitGeometry::Reach(Def, B), W.Profile->MaxPathError, W.Profile->MaxSubstepsPerFrame, Clamped);
				for (int32 Sub = 1; Sub <= Substeps; ++Sub)
				{
					FADResolvedHitShape Shape = B;
					const float Alpha = float(Sub) / Substeps;
					Shape.Transform.Blend(A.Transform, B.Transform, Alpha);
					Shape.HalfExtent = FMath::Lerp(A.HalfExtent, B.HalfExtent, Alpha);
					const FVector From = FMath::Lerp(A.Transform.GetLocation(), B.Transform.GetLocation(), float(Sub - 1) / Substeps);
					FCollisionQueryParams Params(SCENE_QUERY_STAT(ADAttackPrediction), false, Source);
					TArray<FHitResult> Contacts;
					GetWorld()->SweepMultiByChannel(Contacts, From, Shape.Transform.GetLocation(), Shape.Transform.GetRotation(), W.Profile->TraceChannel, FADHitGeometry::MakeShape(Def, Shape), Params);
					const FHitResult* Contact = Contacts.FindByPredicate([&](const FHitResult& H){ return H.GetActor() == Target; });
					if (ADPredictionDebug.GetValueOnGameThread()) DrawDebugLine(GetWorld(), From, Shape.Transform.GetLocation(), FColor::Cyan, false, .5f);
					if (!Contact) continue;
					Params.AddIgnoredActor(Target);
					if (W.Profile->bRequireLineOfSight && GetWorld()->LineTraceTestByChannel(From, Target->GetActorLocation(), ECC_Visibility, Params)) continue;
					FADPredictedHit Hit; Hit.Source = Source; Hit.Window = *Id; Hit.TimeToImpact = Elapsed + Delta * (float(Sub - 1) + Contact->Time) / Substeps; Hit.Location = Contact->ImpactPoint;
					Hits.Add(Hit);
					if (ADPredictionDebug.GetValueOnGameThread()) DrawDebugString(GetWorld(), Target->GetActorLocation(), FString::Printf(TEXT("Impact %.3fs"), Hit.TimeToImpact), nullptr, FColor::Green, .5f);
					break;
				}
				if (Hits.ContainsByPredicate([&](const FADPredictedHit& H){ return H.Source == Source && H.Window == *Id; })) break;
			}
		}
		if (Elapsed >= Horizon) break;
		for (const auto& W : ActiveData->Windows) if (Next >= W.End) SimOpen.Remove(Montage->Notifies[W.NotifyIndex].NotifyStateClass);
		Elapsed += Delta; Owner = NextOwner; Position = Next;
		if (Position >= SectionEnd - SMALL_NUMBER)
		{
			const int32 NextSection = Instance->GetNextSectionID(Section);
			if (NextSection == INDEX_NONE) break;
			float UnusedEnd = 0;
			Montage->GetSectionStartAndEndTime(NextSection, Position, UnusedEnd);
			SimOpen.Reset();
		}
	}
}
