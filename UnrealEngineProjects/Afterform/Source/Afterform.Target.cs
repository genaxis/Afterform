using UnrealBuildTool;
using System.Collections.Generic;

public class AfterformTarget : TargetRules
{
	public AfterformTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("Afterform");
	}
}
