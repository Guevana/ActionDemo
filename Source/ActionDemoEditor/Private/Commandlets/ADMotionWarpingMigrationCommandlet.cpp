#include "Commandlets/ADMotionWarpingMigrationCommandlet.h"

#include "Animation/AnimSequenceBase.h"
#include "Animation/Notifies/ADAnimNotifyState_MotionWarping.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Core/ADLog.h"
#include "FileHelpers.h"
#include "RootMotionModifier.h"

UADMotionWarpingMigrationCommandlet::UADMotionWarpingMigrationCommandlet()
{
	IsClient = false;
	IsEditor = true;
	LogToConsole = true;
}

int32 UADMotionWarpingMigrationCommandlet::Main(const FString& Params)
{
	const bool bApply = FParse::Param(*Params, TEXT("Apply"));
	FAssetRegistryModule& AssetRegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry"));
	IAssetRegistry& AssetRegistry = AssetRegistryModule.Get();
	AssetRegistry.SearchAllAssets(/*bSynchronousSearch=*/true);

	FARFilter Filter;
	Filter.PackagePaths.Add(TEXT("/Game"));
	Filter.ClassPaths.Add(UAnimSequenceBase::StaticClass()->GetClassPathName());
	Filter.bRecursivePaths = true;
	Filter.bRecursiveClasses = true;
	TArray<FAssetData> AnimationAssets;
	AssetRegistry.GetAssets(Filter, AnimationAssets);

	int32 ReplacedCount = 0;
	TArray<UPackage*> DirtyPackages;
	for (const FAssetData& AssetData : AnimationAssets)
	{
		UAnimSequenceBase* Animation = Cast<UAnimSequenceBase>(AssetData.GetAsset());
		if (Animation == nullptr)
		{
			continue;
		}

		bool bChanged = false;
		for (FAnimNotifyEvent& NotifyEvent : Animation->Notifies)
		{
			if (Cast<UADAnimNotifyState_MotionWarping>(NotifyEvent.NotifyStateClass) != nullptr)
			{
				continue;
			}

			UAnimNotifyState_MotionWarping* NativeNotify = Cast<UAnimNotifyState_MotionWarping>(NotifyEvent.NotifyStateClass);
			if (NativeNotify == nullptr || NativeNotify->GetClass() != UAnimNotifyState_MotionWarping::StaticClass())
			{
				continue;
			}

			++ReplacedCount;
			if (!bApply)
			{
				UE_LOG(LogActionDemo, Display, TEXT("[ActionDemo] Would migrate %s: %s"), *GetNameSafe(Animation), *GetNameSafe(NativeNotify));
				continue;
			}

			Animation->Modify();
			UADAnimNotifyState_MotionWarping* ADNotify = NewObject<UADAnimNotifyState_MotionWarping>(Animation, NAME_None, RF_Transactional);
			if (NativeNotify->RootMotionModifier != nullptr)
			{
				ADNotify->RootMotionModifier = DuplicateObject<URootMotionModifier>(NativeNotify->RootMotionModifier, ADNotify);
			}
			NotifyEvent.NotifyStateClass = ADNotify;
			bChanged = true;
		}

		if (bChanged)
		{
			Animation->MarkPackageDirty();
			DirtyPackages.AddUnique(Animation->GetOutermost());
		}
	}

	UE_LOG(LogActionDemo, Display, TEXT("[ActionDemo] AD MotionWarping migration found %d native notify states. Apply=%s"), ReplacedCount, bApply ? TEXT("true") : TEXT("false"));
	if (bApply && !DirtyPackages.IsEmpty())
	{
		const bool bSaved = UEditorLoadingAndSavingUtils::SavePackages(DirtyPackages, /*bOnlyDirty=*/false);
		if (!bSaved)
		{
			UE_LOG(LogActionDemo, Error, TEXT("[ActionDemo] AD MotionWarping migration could not save all modified packages."));
			return 1;
		}
	}
	return 0;
}
