// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;
using System.IO;

public class ActionDemo : ModuleRules
{
	public ActionDemo(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicIncludePaths.AddRange(new string[]
		{
			ModuleDirectory
		});
	
		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"EnhancedInput",
			"GameplayAbilities",
			"GameplayCameras",
			"GameplayTasks",
			"GameplayTags",
			"GameplayStateTreeModule",
			"StateTreeModule",
			"UMG",
			"AIModule"
		});

		// MotionWarping 只在 .cpp 实现中使用，不进入公共头文件。
		PrivateDependencyModuleNames.AddRange(new string[] {
			"MotionWarping"
		});
	}
}
