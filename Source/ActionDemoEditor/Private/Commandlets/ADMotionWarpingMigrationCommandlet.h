#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "ADMotionWarpingMigrationCommandlet.generated.h"

/**
 * 将 /Game 动画资产中的原生 MotionWarping 状态批量替换为 AD MotionWarping。
 * 默认只报告；传入 -Apply 才会保存资产，避免命令行误触造成内容改写。
 */
UCLASS()
class UADMotionWarpingMigrationCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	UADMotionWarpingMigrationCommandlet();
	virtual int32 Main(const FString& Params) override;
};
