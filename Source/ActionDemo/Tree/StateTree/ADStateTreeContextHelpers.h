#pragma once

#include "CoreMinimal.h"
#include "Character/Base/ADCharacterBase.h"
#include "GameFramework/Controller.h"

namespace ADStateTreeContextHelpers
{
	/** 兼容 Character 与 Controller 两种 StateTree Owner 的角色解析；const/非 const 共用同一实现。 */
	inline const AADCharacterBase* ResolveCharacter(const AActor* OwnerActor)
	{
		if (const AADCharacterBase* Character = Cast<AADCharacterBase>(OwnerActor))
		{
			return Character;
		}

		if (const AController* Controller = Cast<AController>(OwnerActor))
		{
			return Cast<AADCharacterBase>(Controller->GetPawn());
		}

		return nullptr;
	}

	inline AADCharacterBase* ResolveCharacter(AActor* OwnerActor)
	{
		return const_cast<AADCharacterBase*>(ResolveCharacter(static_cast<const AActor*>(OwnerActor)));
	}
}
