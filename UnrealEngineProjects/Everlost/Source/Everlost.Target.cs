using UnrealBuildTool;
using System.Collections.Generic;

public class EverlostTarget : TargetRules
{
	public EverlostTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("Everlost");
	}
}
