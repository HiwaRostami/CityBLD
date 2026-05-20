namespace UnrealBuildTool.Rules
{
	public class StreetMapRuntime : ModuleRules
	{
        public StreetMapRuntime(ReadOnlyTargetRules Target)
			: base(Target)
		{
            PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;
            PrecompileForTargets = PrecompileTargetsType.Any;

            PrivateDependencyModuleNames.AddRange(
				new string[] {
                    "Core",
					"CoreUObject",
					"Engine",
					"GeometryAlgorithms",
					"GeometryCore",
					"GeometryFramework",
					"GeometryScriptingCore",
					"RHI",
					"RenderCore",
                    "NavigationSystem"
                }
			);
		}
	}
}