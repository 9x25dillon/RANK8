// RANK//8 — Primary module build rules (Unreal Engine 5.8.4)

using UnrealBuildTool;

public class RANK8 : ModuleRules
{
	public RANK8(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		CppStandard = CppStandardVersion.Cpp20;

		PublicIncludePaths.Add(ModuleDirectory);

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"EngineCameras" // Perlin camera-shake patterns (Runtime plugin, enabled by default)
		});
	}
}
