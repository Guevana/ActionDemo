#pragma once

#include "Animation/ActiveMontageInstanceScope.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimNotifyQueue.h"
#include "Character/Base/ADCharacterBase.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Components/SkeletalMeshComponent.h"

namespace ADMontageNotifySource
{
	/** 主网格才拥有角色战斗通知。Tick/End 不依赖当前播放，仍需隔离同一角色上的附属网格。 */
	inline AADCharacterBase* ResolveCharacter(const USkeletalMeshComponent* Mesh)
	{
		auto* Character = Mesh ? Cast<AADCharacterBase>(Mesh->GetOwner()) : nullptr;
		return Character && Mesh == Character->GetMesh() ? Character : nullptr;
	}

	/** 旧播放实例可能与新动作共用同一 Montage 资产。只在通知开始时校验，End 仍按已登记的 ID 回收。 */
	inline bool IsCurrent(const USkeletalMeshComponent* Mesh, const UAnimSequenceBase* Animation,
		const FAnimNotifyEventReference& Event)
	{
		const auto* Context = Event.GetContextData<UE::Anim::FAnimNotifyMontageInstanceContext>();
		const UAnimInstance* Anim = ResolveCharacter(Mesh) ? Mesh->GetAnimInstance() : nullptr;
		const UAnimMontage* Montage = Cast<UAnimMontage>(Animation);
		const FAnimMontageInstance* Instance = Anim && Montage ? Anim->GetActiveInstanceForMontage(Montage) : nullptr;
		return Context && Instance && Context->MontageInstanceID == Instance->GetInstanceID();
	}

	/** 除了动画正在播放，必须由当前动作登记该播放实例。手动重播同资产不能借用旧攻击。 */
	inline bool IsCurrentAttack(const USkeletalMeshComponent* Mesh, const UAnimSequenceBase* Animation,
		const FAnimNotifyEventReference& Event)
	{
		if (!IsCurrent(Mesh, Animation, Event))
		{
			return false;
		}
		const auto* Combat = CastChecked<AADCharacterBase>(Mesh->GetOwner())->GetCombatComponent();
		const auto* Context = Event.GetContextData<UE::Anim::FAnimNotifyMontageInstanceContext>();
		return Combat && Combat->IsCurrentActionPlayback(Animation, Context->MontageInstanceID);
	}
}
