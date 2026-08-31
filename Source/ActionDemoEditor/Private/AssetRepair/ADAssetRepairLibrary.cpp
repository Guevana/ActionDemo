#include "AssetRepair/ADAssetRepairLibrary.h"

#include "Core/ADLog.h"
#include "Engine/Texture.h"
#include "Materials/MaterialInterface.h"
#include "UObject/Package.h"

int32 UADAssetRepairLibrary::StripMissingTextureStreamingData(UMaterialInterface* Material)
{
	if (Material == nullptr)
	{
		return 0;
	}

	// TextureStreamingData 是 protected UPROPERTY，用反射读写。
	FArrayProperty* ArrayProp = FindFProperty<FArrayProperty>(
		UMaterialInterface::StaticClass(), TEXT("TextureStreamingData"));
	if (ArrayProp == nullptr)
	{
		return 0;
	}

	void* Container = ArrayProp->ContainerPtrToValuePtr<void>(Material);
	FScriptArrayHelper Helper(ArrayProp, Container);

	int32 Removed = 0;
	Material->Modify();
	for (int32 Index = Helper.Num() - 1; Index >= 0; --Index)
	{
		void* ItemPtr = Helper.GetRawPtr(Index);
		FSoftObjectPath* Reference = nullptr;
		const FStructProperty* InnerStructProp = CastField<FStructProperty>(ArrayProp->Inner);
		if (InnerStructProp != nullptr)
		{
			const FStructProperty* SoftProp = FindFProperty<FStructProperty>(InnerStructProp->Struct, FName(TEXT("TextureReference")));
			Reference = SoftProp != nullptr
				? reinterpret_cast<FSoftObjectPath*>(SoftProp->ContainerPtrToValuePtr<void>(ItemPtr))
				: nullptr;
		}
		if (Reference == nullptr || !Reference->IsValid())
		{
			continue;
		}
		// 条目仅在纹理资产确实不存在时才移除；存在但未加载的引用保持原样。
		const UObject* Resolved = Reference->ResolveObject();
		if (Resolved == nullptr && Cast<UTexture>(Reference->TryLoad()) == nullptr)
		{
			UE_LOG(LogActionDemo, Warning,
				TEXT("[ActionDemo] Removed stale texture streaming entry -> %s from %s"),
				*Reference->ToString(), *Material->GetName());
			Helper.RemoveValues(Index);
			++Removed;
		}
	}

	if (Removed > 0)
	{
		Material->PostEditChange();
		Material->MarkPackageDirty();
	}
	return Removed;
}
