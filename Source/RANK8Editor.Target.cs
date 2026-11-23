// RANK//8 — Editor target rules (Unreal Engine 5.8.4)

using UnrealBuildTool;
using System.Collections.Generic;

public class RANK8EditorTarget : TargetRules
{
	public RANK8EditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V7;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
		ExtraModuleNames.Add("RANK8");
	}
}
