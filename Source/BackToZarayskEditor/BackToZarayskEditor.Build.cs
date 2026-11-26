// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class BackToZarayskEditor : ModuleRules
{
	public BackToZarayskEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicIncludePaths.Add(System.IO.Path.Combine(ModuleDirectory, ".."));

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"BackToZaraysk",
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Slate",
			"SlateCore",
			"InputCore",
			"UnrealEd",
			"AssetTools",
			"AssetDefinition",
			"GraphEditor",
			"PropertyEditor",
			"EditorStyle",
			"ToolMenus",
			"ApplicationCore",
			"DesktopPlatform",
			"ContentBrowser",
			"AssetRegistry",
			"KismetWidgets",
			"EditorFramework",
			"ToolMenus",
			"MessageLog",
		});
	}
}
