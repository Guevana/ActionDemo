#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Components/Combat/ADCombatHitTypes.h"
#include "Components/Combat/ADHitDetectionProfile.h"
#include "UObject/ObjectKey.h"
#include "Components/Combat/ADHitGeometry.h"
#include "Components/Combat/ADAttackPredictionData.h"
#include "ADHitDetectionComponent.generated.h"

class AADCharacterBase;
class AADCombatProjectile;
class UAnimSequenceBase;
class USkeletalMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FADHitConfirmedSignature, const FADCombatHitEventData&, HitData);

/**
 * 角色命中检测运行时边界。
 * AnimNotifyState 只提供窗口时机与 Profile；连续 Sweep、实例隔离、去重和标准事件构造集中在这里。
 */
UCLASS(ClassGroup=(ActionDemo), BlueprintType, Blueprintable, meta=(BlueprintSpawnableComponent))
class ACTIONDEMO_API UADHitDetectionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UADHitDetectionComponent();

	UPROPERTY(BlueprintAssignable, Category = "ActionDemo|Hit")
	FADHitConfirmedSignature OnHitConfirmed;

	void BeginHitWindow(
		int32 NotifyInstanceID,
		UAnimSequenceBase* SourceAnimation,
		UADHitDetectionProfile* Profile,
		USkeletalMeshComponent* SourceMeshComp,
		UAnimNotifyState* Notify);

	bool HasHitTarget(const FADHitWindowIdentity& Id, AActor* Target) const;
	/** 仅查询真实已开窗口。未初始化或禁用的体积没有可用于预测的快照。 */
	bool GetPredictionSnapshot(const FADHitWindowIdentity& Id, int32 VolumeIndex, FTransform& Out) const;

	void UpdateHitWindow(int32 NotifyInstanceID, UAnimSequenceBase* SourceAnimation, float DeltaTime);
	void EndHitWindow(int32 NotifyInstanceID, UAnimSequenceBase* SourceAnimation);

	/** 死亡、EndPlay 和战斗强制复位的统一清理入口。 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Hit")
	void ResetHitWindows();

	/** 仅供窗口绑定投射物回报碰撞；返回 true 表示已消费有效角色命中。 */
	bool SubmitProjectileHit(int32 NotifyInstanceID, const AADCombatProjectile& Projectile, AActor* HitActor,
		bool bFromSweep, const FHitResult& HitResult);

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	using FResolvedHitShape = FADResolvedHitShape;

	struct FVolumeHit
	{
		FHitResult Hit;
		FVector Probe = FVector::ZeroVector;
		FVector VisibilityOrigin = FVector::ZeroVector;
	};

	struct FActiveVolumeState
	{
		bool bEnabled = true;
		bool bHasPreviousPose = false;
		bool bClampWarningEmitted = false;
		FTransform SnapshotAnchorTransform = FTransform::Identity;
		FVector PreviousOwnerLocation = FVector::ZeroVector;
		FResolvedHitShape PreviousShape;
	};

	struct FActiveHitWindow
	{
		FADHitWindowIdentity Identity;
		TWeakObjectPtr<UAnimSequenceBase> SourceAnimation;
		TWeakObjectPtr<UADHitDetectionProfile> Profile;
		TWeakObjectPtr<USkeletalMeshComponent> SourceMeshComponent;
		TWeakObjectPtr<AADCombatProjectile> Projectile;
		FADHitSourceContext SourceContext;
		TArray<FActiveVolumeState> VolumeStates;
		TSet<TObjectKey<AActor>> HitActors;
	};

	AADCharacterBase* GetOwnerCharacter() const;
	bool IsWindowContextCurrent(const FActiveHitWindow& Window) const;
	bool InitializeVolumeState(FActiveHitWindow& Window, int32 VolumeIndex);
	bool ResolveVolumeShape(const FActiveHitWindow& Window, int32 VolumeIndex, FResolvedHitShape& OutShape) const;
	bool ResolveNamedMeshTransform(const FActiveHitWindow& Window, FName Name, FTransform& OutTransform) const;
	void EvaluateWindow(int32 NotifyInstanceID, FActiveHitWindow& Window);
	void SweepVolume(int32 NotifyInstanceID, FActiveHitWindow& Window, int32 VolumeIndex, TArray<FVolumeHit>& OutHits);
	void ExecuteShapeSweep(
		const FActiveHitWindow& Window,
		const FADHitVolumeDefinition& Definition,
		const FVector& StartLocation,
		const FResolvedHitShape& SegmentEnd,
		const FVector& OwnerStart,
		const FVector& OwnerEnd,
		TArray<FVolumeHit>& OutHitResults) const;
	bool IsCandidateObstructed(const FActiveHitWindow& Window, const AADCharacterBase* TargetCharacter, const FVector& QueryOrigin) const;
	bool ProcessHitResult(int32 NotifyInstanceID, AActor* ExplicitHitActor, const FHitResult& HitResult,
		const FVector& Probe, const FVector& VisibilityOrigin, bool bFromSweep = true);
	void SpawnWindowProjectile(int32 NotifyInstanceID);
	void EndHitWindowInternal(int32 NotifyInstanceID);
	void ReleaseHitWindow(int32 NotifyInstanceID, const FActiveHitWindow& Window);

	TMap<int32, FActiveHitWindow> ActiveWindows;
};
