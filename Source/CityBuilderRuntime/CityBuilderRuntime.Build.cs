// Copyright WorldBLD LLC. All rights reserved.

using UnrealBuildTool;

public class CityBuilderRuntime : ModuleRules
{
	public CityBuilderRuntime(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;
		PrecompileForTargets = PrecompileTargetsType.Any;
		//OptimizeCode = CodeOptimization.Never;
		
        PublicDependencyModuleNames.AddRange(new string[]
		{
			// Core Engine Dependencies (keep Alphabetical please)
			"Core",
			"CoreUObject",
            "DeveloperSettings",
            "DynamicMesh",
			"Engine",
			"GameplayTags",
			"InputCore",
            "Landscape",
			"MassSpawner",
			"MeshConversion",
			"PhysicsCore",
            "ProceduralMeshComponent",
            "Projects",
			"Slate",
			"SlateCore",
			"ZoneGraph",
			// Internal Dependencies
			"StreetMapRuntime",
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			// Core Engine Dependencies (keep Alphabetical please)
			"GeometryAlgorithms",
			"GeometryCore",
			"GeometryFramework",
			"GeometryScriptingCore",
			"MeshDescription",
			"RenderCore",
			"StaticMeshDescription",
        });

		// Allow for editor-specific functionality
		if (Target.Type == TargetType.Editor) 
		{
			PrivateDependencyModuleNames.AddRange(new string[] 
			{
				"ComponentVisualizers",
				"EditorScriptingUtilities",
				"EditorSubsystem",
				"SubobjectDataInterface",
				"TypedElementFramework",
				"TypedElementRuntime",
				"UnrealEd",
			});
		}
	}
}
