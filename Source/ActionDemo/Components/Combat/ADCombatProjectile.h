#pragma once

#include "CoreMinimal.h"
#include "Components/Combat/ADCombatHitTypes.h"
#include "GameFramework/Actor.h"
#include "ADCombatProjectile.generated.h"

class UADHitDetectionComponent;
class UProjectileMovementComponent;
class USphereComponent;

/** 只在所属 AD Hit Detection 窗口内存活的最小直线投射物。 */
UCLASS(BlueprintType, Blueprintable)
class ACTIONDEMO_API AADCombatProjectile : public AActor
{
	GENERATED_BODY()

public:
	AADCombatProjectile();

	void InitializeProjectile(UADHitDetectionComponent* InHitDetectionComponent, int32 InNotifyInstanceID, const FADHitSourceContext& InSourceContext);

	virtual void NotifyHit(
		UPrimitiveComponent* MyComp,
		AActor* Other,
		UPrimitiveComponent* OtherComp,
		bool bSelfMoved,
		FVector HitLocation,
		FVector HitNormal,
		FVector NormalImpulse,
		const FHitResult& Hit) override;

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void HandleBeginOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ActionDemo|Hit")
	TObjectPtr<USphereComponent> CollisionComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ActionDemo|Hit")
	TObjectPtr<UProjectileMovementComponent> ProjectileMovement;

	UPROPERTY(Transient)
	FADHitSourceContext SourceContext;

private:
	/** 使用本次攻击冻结的目标初始化直线速度与原生 Homing。无有效目标时保留直线弹道。 */
	void InitializeHomingFromSourceContext();

	TWeakObjectPtr<UADHitDetectionComponent> HitDetectionComponent;
	int32 NotifyInstanceID = INDEX_NONE;
};
