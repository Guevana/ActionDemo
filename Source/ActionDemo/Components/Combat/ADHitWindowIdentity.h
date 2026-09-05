#pragma once
#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "ADHitWindowIdentity.generated.h"
/** 一个通知的一次经过；不能仅用 Profile 区分多段攻击。 */
USTRUCT(BlueprintType)
struct ACTIONDEMO_API FADHitWindowIdentity
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadOnly) int32 ActionSerial = INDEX_NONE;
	UPROPERTY(BlueprintReadOnly) TObjectPtr<UAnimNotifyState> Notify = nullptr;
	UPROPERTY(BlueprintReadOnly) int32 Occurrence = 0;
	bool operator==(const FADHitWindowIdentity& R) const { return ActionSerial == R.ActionSerial && Notify == R.Notify && Occurrence == R.Occurrence; }
	bool IsValid() const { return ActionSerial != INDEX_NONE && Notify && Occurrence > 0; }
};
