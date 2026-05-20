// Copyright 2023 WorldBLD. All rights reserved. 

using UnrealBuildTool;
using System.IO;

public class CityUtilsEditorScripting : ModuleRules
{
	public CityUtilsEditorScripting(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;
		
		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
		});	
		
		PrivateDependencyModuleNames.AddRange(new string[]
		{
			// Core Engine Dependencies (keep Alphabetical please)
            "AssetRegistry",
            "AssetTools",
            "BlueprintGraph",
            "Blutility",
            "CoreUObject",
            "EditorStyle",
            "Engine",
            "InputCore",
			"GameProjectGeneration",
            "Json",
            "JsonUtilities",
            "LevelEditor",
            "ProceduralMeshComponent",
            "Projects",
            "Slate",
            "SlateCore",
			"UATHelper",
            "UnrealEd",
            "UMGEditor",
		});
	}
}
