#include "Animation/Notifies/ADAnimNotifyState_MotionWarping.h"

#include "Character/Base/ADCharacterBase.h"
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
	if (AADCharacterBase* Character = MotionWarpingComp != nullptr ? Cast<AADCharacterBase>(MotionWarpingComp->GetOwner()) : nullptr)
	{
		Character->GetMotionWarpingCollisionScopeComponent()->BeginWarpScope(Modifier, bIgnoreEnemyCollision);
	}
	Super::OnRootMotionModifierActivate(MotionWarpingComp, Modifier);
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
