#pragma once
#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "ADSetupEliteSwordsmanCommandlet.generated.h"

/** 可重复的强敌资产装配。复制始终经 AssetTools，源包不修改。 */
UCLASS()
class UADSetupEliteSwordsmanCommandlet : public UCommandlet
{
	GENERATED_BODY()
public:
	virtual int32 Main(const FString& Params) override;
};
