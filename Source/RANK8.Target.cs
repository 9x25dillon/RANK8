// RANK//8 — Game target rules (Unreal Engine 5.8.4)

using UnrealBuildTool;
using System.Collections.Generic;

public class RANK8Target : TargetRules
{
	public RANK8Target(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V7;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
		ExtraModuleNames.Add("RANK8");
	}
}
