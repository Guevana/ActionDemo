#include "Components/Combat/ADCombatProjectile.h"

#include "Character/Base/ADCharacterBase.h"
#include "Components/Combat/ADHitDetectionComponent.h"
#include "Components/SphereComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"

AADCombatProjectile::AADCombatProjectile()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;
	InitialLifeSpan = 10.0f;

	CollisionComponent = CreateDefaultSubobject<USphereComponent>(TEXT("CollisionComponent"));
	SetRootComponent(CollisionComponent);
	CollisionComponent->InitSphereRadius(18.0f);
	CollisionComponent->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	CollisionComponent->SetCollisionObjectType(ECC_WorldDynamic);
	CollisionComponent->SetCollisionResponseToAllChannels(ECR_Ignore);
	CollisionComponent->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	CollisionComponent->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	CollisionComponent->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
	CollisionComponent->SetGenerateOverlapEvents(true);
	CollisionComponent->OnComponentBeginOverlap.AddDynamic(this, &ThisClass::HandleBeginOverlap);

	ProjectileMovement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("ProjectileMovement"));
	ProjectileMovement->UpdatedComponent = CollisionComponent;
	ProjectileMovement->InitialSpeed = 3000.0f;
	ProjectileMovement->MaxSpeed = 3000.0f;
	ProjectileMovement->ProjectileGravityScale = 0.0f;
	ProjectileMovement->bRotationFollowsVelocity = true;
	ProjectileMovement->bSweepCollision = true;
}

void AADCombatProjectile::InitializeProjectile(
	UADHitDetectionComponent* InHitDetectionComponent,
	int32 InNotifyInstanceID,
	const FADHitSourceContext& InSourceContext)
{
	HitDetectionComponent = InHitDetectionComponent;
	NotifyInstanceID = InNotifyInstanceID;
	SourceContext = InSourceContext;

	if (SourceContext.InstigatorCharacter != nullptr)
	{
		CollisionComponent->IgnoreActorWhenMoving(SourceContext.InstigatorCharacter, true);
	}
}

void AADCombatProjectile::NotifyHit(
	UPrimitiveComponent* MyComp,
	AActor* Other,
	UPrimitiveComponent* OtherComp,
	bool bSelfMoved,
	FVector HitLocation,
	FVector HitNormal,
	FVector NormalImpulse,
	const FHitResult& Hit)
{
	Super::NotifyHit(MyComp, Other, OtherComp, bSelfMoved, HitLocation, HitNormal, NormalImpulse, Hit);

	// 角色走 Overlap 入口；任何阻挡都表示投射物撞到场景，立即结束。
	if (Cast<AADCharacterBase>(Other) == nullptr)
	{
		Destroy();
	}
}

void AADCombatProjectile::HandleBeginOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	UADHitDetectionComponent* Component = HitDetectionComponent.Get();
	if (Component == nullptr || NotifyInstanceID == INDEX_NONE)
	{
		Destroy();
		return;
	}

	if (Component->SubmitProjectileHit(NotifyInstanceID, OtherActor, SweepResult))
	{
		Destroy();
	}
}
