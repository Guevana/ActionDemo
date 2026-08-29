#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "ADActionFreezableInterface.generated.h"

UINTERFACE(BlueprintType)
class ACTIONDEMO_API UADActionFreezableInterface : public UInterface
{
	GENERATED_BODY()
};

/** 可把当前动作停在当前帧，并在一段时间后继续的通用接口。 */
class ACTIONDEMO_API IADActionFreezableInterface
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "ActionDemo|Combat")
	void FreezeCurrentAction(float Duration);
};
