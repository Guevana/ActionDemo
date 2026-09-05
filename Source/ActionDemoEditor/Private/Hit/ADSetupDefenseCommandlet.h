#pragma once
#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "ADSetupDefenseCommandlet.generated.h"

/** 一次性、幂等的飞雪弹刀接线入口；资产始终经 UE 对象和 SavePackage 修改。 */
UCLASS()
class UADSetupDefenseCommandlet : public UCommandlet
{
	GENERATED_BODY()
public:
	virtual int32 Main(const FString& Params) override;
};
