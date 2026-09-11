#include "Animation/ADEnemyAnimInstance.h"
#include "Character/Enemy/ADEnemyCharacter.h"
#include "Components/Combat/ADEnemyHitReactionComponent.h"

void UADEnemyAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	const auto* Enemy = Cast<AADEnemyCharacter>(TryGetPawnOwner());
	if (!Enemy) { MoveForward = MoveRight = ArmorHitTime = ArmorHitWeight = 0.f; bDead = false; return; }
	const FVector LocalVelocity = Enemy->GetActorTransform().InverseTransformVectorNoScale(Enemy->GetVelocity());
	MoveForward = LocalVelocity.X; MoveRight = LocalVelocity.Y;
	bDead = Enemy->IsDead();
	const auto Feedback = Enemy->GetEnemyHitReactionComponent()->GetArmorFeedbackSnapshot();
	ArmorHitTime = Feedback.Time;
	ArmorHitWeight = Feedback.Weight;
}
