#include "Animation/Notifies/ADAnimNotifyState_MotionWarping.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Character/Base/ADCharacterBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Components/Combat/ADMotionWarpingCollisionScopeComponent.h"
#include "MotionWarpingComponent.h"
#include "RootMotionModifier.h"

FString UADAnimNotifyState_MotionWarping::GetNotifyName_Implementation() const
{
	return TEXT("AD MotionWarping");
}

URootMotionModifier* UADAnimNotifyState_MotionWarping::AddRootMotionModifier_Implementation(
	UMotionWarpingComponent* MotionWarpingComp,
	const UAnimSequenceBase* Animation,
	float StartTime,
	float EndTime) const
{
	// Motion Warping 直接扫描正在提取根运动的 Montage，不经过 NotifyBegin 的实例上下文。
	const auto* Character = MotionWarpingComp ? Cast<AADCharacterBase>(MotionWarpingComp->GetOwner()) : nullptr;
	const auto* Mesh = Character ? Character->GetMesh() : nullptr;
	const auto* Montage = Cast<UAnimMontage>(Animation);
	const auto* Anim = Mesh ? Mesh->GetAnimInstance() : nullptr;
	const auto* Instance = Anim && Montage ? Anim->GetActiveInstanceForMontage(Montage) : nullptr;
	if (!Instance || Character->GetMotionWarpingComponent() != MotionWarpingComp
		|| !Character->GetCombatComponent()->IsCurrentActionPlayback(Animation, Instance->GetInstanceID()))
	{
		return nullptr;
	}

	URootMotionModifier* Modifier = Super::AddRootMotionModifier_Implementation(MotionWarpingComp, Animation, StartTime, EndTime);
	if (Modifier != nullptr)
	{
		// 引擎 OnBecomeRelevant 只在 Delegate 未绑定时才绑默认回调；这里抢先绑定并在自身回调中转发 Super，
		// 因而既能插入项目策略，也不会丢失现有蓝图 OnWarpBegin/Update/End 行为。
		UADAnimNotifyState_MotionWarping* MutableThis = const_cast<UADAnimNotifyState_MotionWarping*>(this);
		Modifier->OnActivateDelegate.BindDynamic(MutableThis, &ThisClass::HandleModifierActivated);
		Modifier->OnUpdateDelegate.BindDynamic(MutableThis, &ThisClass::HandleModifierUpdated);
		Modifier->OnDeactivateDelegate.BindDynamic(MutableThis, &ThisClass::HandleModifierDeactivated);
	}
	return Modifier;
}

void UADAnimNotifyState_MotionWarping::HandleModifierActivated(UMotionWarpingComponent* MotionWarpingComp, URootMotionModifier* Modifier)
{
	UpdateWarpTargetFromCurrentAttack(MotionWarpingComp, Modifier);
	if (AADCharacterBase* Character = MotionWarpingComp != nullptr ? Cast<AADCharacterBase>(MotionWarpingComp->GetOwner()) : nullptr)
	{
		Character->GetMotionWarpingCollisionScopeComponent()->BeginWarpScope(Modifier, bIgnoreEnemyCollision);
	}
	Super::OnRootMotionModifierActivate(MotionWarpingComp, Modifier);
}

void UADAnimNotifyState_MotionWarping::UpdateWarpTargetFromCurrentAttack(
	UMotionWarpingComponent* MotionWarpingComp,
	URootMotionModifier* Modifier) const
{
	URootMotionModifier_Warp* WarpModifier = Cast<URootMotionModifier_Warp>(Modifier);
	AADCharacterBase* Character = MotionWarpingComp != nullptr ? Cast<AADCharacterBase>(MotionWarpingComp->GetOwner()) : nullptr;
	if (WarpModifier == nullptr || Character == nullptr || Character->GetCombatComponent() == nullptr
		|| WarpModifier->WarpTargetName.IsNone())
	{
		return;
	}

	AADCharacterBase* AttackTarget = Character->GetCombatComponent()->GetCurrentActionTargetCharacter();
	if (!AADCharacterBase::IsAliveCombatTarget(AttackTarget, Character))
	{
		// 目标无效时必须移除旧 Target，避免下一次窗口消费上一动作残留的位置。
		MotionWarpingComp->RemoveWarpTarget(WarpModifier->WarpTargetName);
		return;
	}

	FVector ToTarget = AttackTarget->GetActorLocation() - Character->GetActorLocation();
	ToTarget.Z = 0.0f;
	if (ToTarget.IsNearlyZero())
	{
		MotionWarpingComp->RemoveWarpTarget(WarpModifier->WarpTargetName);
		return;
	}

	const FVector ForwardToTarget = ToTarget.GetSafeNormal();
	const FVector RightToTarget = FVector::CrossProduct(FVector::UpVector, ForwardToTarget).GetSafeNormal();
	const FVector TargetLocation = AttackTarget->GetActorLocation()
		+ ForwardToTarget * WarpTargetForwardOffset
		+ RightToTarget * WarpTargetRightOffset
		+ FVector::UpVector * WarpTargetUpOffset;
	const FRotator TargetRotation(0.0f, ForwardToTarget.Rotation().Yaw, 0.0f);
	MotionWarpingComp->AddOrUpdateWarpTargetFromTransform(
		WarpModifier->WarpTargetName,
		FTransform(TargetRotation, TargetLocation));
}

void UADAnimNotifyState_MotionWarping::HandleModifierUpdated(UMotionWarpingComponent* MotionWarpingComp, URootMotionModifier* Modifier)
{
	Super::OnRootMotionModifierUpdate(MotionWarpingComp, Modifier);
}

void UADAnimNotifyState_MotionWarping::HandleModifierDeactivated(UMotionWarpingComponent* MotionWarpingComp, URootMotionModifier* Modifier)
{
	if (AADCharacterBase* Character = MotionWarpingComp != nullptr ? Cast<AADCharacterBase>(MotionWarpingComp->GetOwner()) : nullptr)
	{
		Character->GetMotionWarpingCollisionScopeComponent()->EndWarpScope(Modifier);
	}
	Super::OnRootMotionModifierDeactivate(MotionWarpingComp, Modifier);
}
