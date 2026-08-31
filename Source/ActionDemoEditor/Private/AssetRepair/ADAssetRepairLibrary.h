#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ADAssetRepairLibrary.generated.h"

class UMaterialInterface;

/**
 * 编辑器资产修复工具库。
 * 处理第三方导入资产的历史遗留问题（如材质纹理流送缓存中的缺失包软引用）；
 * 只移除指向已不存在资产的陈旧缓存条目，不改动材质表现。
 */
UCLASS()
class UADAssetRepairLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * 移除材质纹理流送缓存（TextureStreamingData）中 TextureReference 指向不存在资产的陈旧条目。
	 * 返回移除数量；资产有变更时标记脏包并 PostEditChange。
	 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Editor|Repair")
	static int32 StripMissingTextureStreamingData(UMaterialInterface* Material);
};
