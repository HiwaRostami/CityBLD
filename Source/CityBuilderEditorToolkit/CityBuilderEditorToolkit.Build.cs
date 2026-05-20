// Copyright WorldBLD LLC. All rights reserved.

using UnrealBuildTool;

public class CityBuilderEditorToolkit : ModuleRules
{
	public CityBuilderEditorToolkit(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;
				
		PublicDependencyModuleNames.AddRange(new string[]
		{
			// Core Engine Dependencies (keep Alphabetical please)
			"ApplicationCore",
			"AssetManagerEditor",
			"AssetRegistry",
			"AssetTools",
			"BlueprintGraph",
			"Blutility",
			"ComponentVisualizers",
			"ContentBrowser",
			"ContentBrowserData",
			"Core",
			"CoreUObject",
			"DetailCustomizations",
			"DeveloperSettings",
			"DynamicMesh",
			"EditorFramework",
			"EditorScriptingUtilities",
			"EditorStyle",
			"EditorWidgets",
			"Engine",
			"GameplayTags",
			"GeometryScriptingEditor",
			"InputCore",
			"InteractiveToolsFramework",
			"Json",
            "JsonUtilities",
			"LevelEditor",
			"MeshConversion",
			"ProceduralMeshComponent",
			"Projects",
			"Slate",
			"SlateCore",
			"UnrealEd",
			"UMG",
			"UMGEditor",
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			// Internal Module Dependencies (from this plugin)
			"CityBuilderRuntime",
			// Engine Dependencies
			"GeometryAlgorithms",
			"GeometryCore",
			"GeometryFramework",
			"GeometryScriptingCore",
			"MeshDescription",
			"ModelingComponents",
			"ModelingComponentsEditorOnly",
			"OpenSSL",
			"PlatformCryptoOpenSSL",
			"RenderCore",
			"StaticMeshDescription",
		});

        PrivateIncludePaths.AddRange(new string[] {
            System.IO.Path.Combine(GetModuleDirectory("Slate"), "Private"),
        });

        AddEngineThirdPartyPrivateStaticDependencies(Target, "OpenSSL");

// [PROD-REM] START
        PrivateDefinitions.Add("CITYBLD_LANE_CHECKS=1");
// [PROD-REM] END
    }
}
