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
			"Niagara",
			"StateTreeModule",
			"UMG",
			"AIModule",
			"NavigationSystem",
			"MotionWarping"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"CinematicCamera",
			"LevelSequence",
			"MovieScene",
			"MovieSceneTracks"
		});

		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.Add("AssetRegistry");
		}
	}
}
