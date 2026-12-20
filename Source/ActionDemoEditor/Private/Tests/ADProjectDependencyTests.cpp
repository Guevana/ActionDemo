#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AssetRegistry/AssetRegistryModule.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADProjectPackageDependenciesTest, "ActionDemo.Validation.ProjectDependencies",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADProjectPackageDependenciesTest::RunTest(const FString& Parameters)
{
	// 与 .gitignore 的源包目录一致。开发机可能恰好装有这些资产，干净检出仍须能独立加载。
	auto IsSourcePack = [](const FString& Path)
	{
		return Path.StartsWith(TEXT("/Game/ARPG_Samurai/")) || Path.StartsWith(TEXT("/Game/Model/"))
			|| Path.StartsWith(TEXT("/Game/Wuwa/"));
	};

	IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	Registry.SearchAllAssets(/*bSynchronousSearch=*/true);
	TArray<FAssetData> Assets;
	Registry.GetAssetsByPath(TEXT("/Game"), Assets, /*bRecursive=*/true, /*bIncludeOnlyOnDiskAssets=*/true);
	TSet<FName> Packages;
	TSet<FName> ProjectPackages;
	for (const FAssetData& Asset : Assets)
	{
		const FString Path = Asset.PackageName.ToString();
		if (IsSourcePack(Path)) continue;
		Packages.Add(Asset.PackageName);
		if (Path.StartsWith(TEXT("/Game/ActionDemo/")))
		{
			ProjectPackages.Add(Asset.PackageName);
			if (Asset.IsRedirector()) AddError(FString::Printf(TEXT("项目仍有重定向器 %s"), *Path));
		}
	}
	if (!TestFalse(TEXT("项目资产已登记"), ProjectPackages.IsEmpty())) return false;

	// 扫描所有磁盘包的每条软硬依赖，覆盖未从角色或运行时地图引用的第三方演示关卡。
	TArray<FName> Dependencies;
	for (const FName Package : Packages)
	{
		Dependencies.Reset();
		Registry.GetDependencies(Package, Dependencies, UE::AssetRegistry::EDependencyCategory::Package);
		for (const FName Dependency : Dependencies)
		{
			if (Packages.Contains(Dependency)) continue;
			const FString Path = Dependency.ToString();
			if (!Path.StartsWith(TEXT("/Game/"))) continue;
			AddError(FString::Printf(TEXT("%s 引用了%s %s"), *Package.ToString(),
				IsSourcePack(Path) ? TEXT("版本库忽略的源资产") : TEXT("缺失的磁盘包"), *Path));
		}
	}
	AddInfo(FString::Printf(TEXT("Project packages=%d, checked Game packages=%d"), ProjectPackages.Num(), Packages.Num()));
	return !HasAnyErrors();
}
#endif
