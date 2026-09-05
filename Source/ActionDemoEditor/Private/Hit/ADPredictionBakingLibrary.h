#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ADPredictionBakingLibrary.generated.h"
class UADCombatActionData;

UCLASS()
class UADPredictionBakingLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	/** 从通知和动画生成缓存；不修改 Montage，也不执行通知。 */
	UFUNCTION(BlueprintCallable, Category="ActionDemo|Editor|Prediction")
	static bool Bake(UADCombatActionData* Action, const FString& PackagePath, FString& Error);
};
