#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Components/Combat/ADCombatHitTypes.h"
#include "ADAudioWiringLibrary.generated.h"

class UAnimMontage;
class UADCombatActionData;
class UADCombatAudioProfile;
class UADHitDetectionProfile;

/**
 * 编辑器专用音频接线工具库。
 * 供 Editor Python/Commandlet 调用：读取 Montage 通知数据（Python 无法访问 protected 属性）、
 * 放置/清理 AD Combat Audio 通知、接线 ActionData 音频 Profile 与 HitProfile 命中强度。
 * 只做机械读写，不内置任何动作清单。
 */
UCLASS()
class UADAudioWiringLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** 导出 Montage 的 Section 与通知数据（含 HitProfile 引用与音频 EventId）为 JSON。 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Editor|Audio")
	static bool DumpMontageData(const UAnimMontage* Montage, FString& OutJson, FString& OutError);

	/** 在 Montage 指定时间放置一个 AD Combat Audio 通知；重复调用幂等（同时间同 EventId 跳过）。 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Editor|Audio")
	static bool AddCombatAudioNotify(UAnimMontage* Montage, float Time, FName EventId, FString& OutError);

	/** 移除 Montage 内全部 AD Combat Audio 通知，返回移除数量。 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Editor|Audio")
	static int32 RemoveCombatAudioNotifies(UAnimMontage* Montage);

	/** 设置动作数据资产共享的音频 Profile 并保存标记。 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Editor|Audio")
	static bool SetActionDataAudioProfile(UADCombatActionData* ActionData, UADCombatAudioProfile* Profile, FString& OutError);

	/** 设置 HitProfile 命中强度并保存标记。 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Editor|Audio")
	static bool SetHitProfileImpactStrength(UADHitDetectionProfile* Profile, EADCombatImpactStrength Strength, FString& OutError);
};
