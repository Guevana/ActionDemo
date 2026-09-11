#pragma once
#include "CoreMinimal.h"
#include "EditorValidatorBase.h"
#include "ADEliteSwordsmanValidator.generated.h"

/** 保护强敌反馈的持刀链与预测锚点，防止资产修改使加法反馈影响攻击轨迹。 */
UCLASS()
class UADAssetValidator_EliteSwordsman : public UEditorValidatorBase
{
	GENERATED_BODY()
protected:
	virtual bool CanValidateAsset_Implementation(const FAssetData& AssetData, UObject* Asset, FDataValidationContext& Context) const override;
	virtual EDataValidationResult ValidateLoadedAsset_Implementation(const FAssetData& AssetData, UObject* Asset, FDataValidationContext& Context) override;
};
