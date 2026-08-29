#include "Character/Enemy/ADEnemyHitReactionTypes.h"

int32 ADGetEnemyHitReactionRequestPriority(const EADEnemyHitReactionRequestType RequestType)
{
	switch (RequestType)
	{
	case EADEnemyHitReactionRequestType::Launch:
	case EADEnemyHitReactionRequestType::KnockDown:
		return 4;
	case EADEnemyHitReactionRequestType::AirHit:
		return 3;
	case EADEnemyHitReactionRequestType::DownedHit:
		return 2;
	case EADEnemyHitReactionRequestType::GroundHit:
		return 1;
	default:
		return 0;
	}
}
