// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;
using System.IO;

public class BackToZaraysk : ModuleRules
{
	public BackToZaraysk(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"UMG",
			"AIModule",
			"GameplayTasks",
			"NavigationSystem",
			"Water",
			"IrisCore",
			"NetCore",
			"AdvancedWidgets",
			// Ballistics surface settings + PhysicalMaterial SurfaceType
			"DeveloperSettings",
			"PhysicsCore"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"ProceduralMeshComponent",
			"RenderCore",
			"RHI",
			"Sockets",
			"OnlineSubsystemUtils"
		});

		// Ensure generated includes like "BackToZaraysk/Characters/..." resolve by adding the parent Source directory
		PublicIncludePaths.AddRange(new string[]
		{
			Path.Combine(ModuleDirectory, "..")
		});

		// Slate UI for UMG widgets
		PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore", "ApplicationCore" });

		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.AddRange(new string[]
			{
				"UnrealEd",
				"PropertyEditor",
				"DetailCustomizations",
				"EditorStyle",
				"LevelEditor",
				"EditorSubsystem",
				"InputCore"
			});
		}
	}
}
