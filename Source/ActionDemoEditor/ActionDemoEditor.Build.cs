using UnrealBuildTool;

public class ActionDemoEditor : ModuleRules
{
	public ActionDemoEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"ActionDemo",
			"AssetRegistry",
			"AssetTools",
			"AnimGraph",
			"AnimationBlueprintLibrary",
			"AnimGraphRuntime",
			"BlueprintGraph",
			"ControlRig",
			"Niagara",
			"Core",
			"CoreUObject",
			"DataValidation",
			"Engine",
			"EnhancedInput",
			"GameplayAbilities",
			"GameplayCameras",
			"GameplayTags",
			"InputCore",
			"Json",
			"LevelSequence",
			"MotionWarping",
			"MovieScene",
			"MovieSceneTracks",
			"Slate",
			"SlateCore",
			"PropertyBindingUtils",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"StateTreeEditorModule",
			"ToolMenus",
			"UMG",
			"UnrealEd"
		});
	}
}
