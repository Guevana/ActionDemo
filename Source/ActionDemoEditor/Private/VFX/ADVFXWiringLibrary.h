#pragma once
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ADVFXWiringLibrary.generated.h"
class UAnimMontage; class UADCombatActionData; class UADCombatVFXProfile;
UCLASS()
class UADVFXWiringLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	UFUNCTION(BlueprintCallable, Category="ActionDemo|Editor|VFX") static bool DumpMontageVFXData(const UAnimMontage* Montage, FString& OutJson);
	UFUNCTION(BlueprintCallable, Category="ActionDemo|Editor|VFX") static bool AddCombatVFXNotify(UAnimMontage* Montage, float Time, FName EventId);
	UFUNCTION(BlueprintCallable, Category="ActionDemo|Editor|VFX") static bool AddCombatVFXWindow(UAnimMontage* Montage, float Time, float Duration, FName EventId);
	UFUNCTION(BlueprintCallable, Category="ActionDemo|Editor|VFX") static int32 RemoveLegacyNiagaraNotifies(UAnimMontage* Montage);
	UFUNCTION(BlueprintCallable, Category="ActionDemo|Editor|VFX") static bool SetActionDataVFXProfile(UADCombatActionData* ActionData, UADCombatVFXProfile* Profile);
};
