using UnrealBuildTool;
using System.Collections.Generic;

public class EverlostEditorTarget : TargetRules
{
	public EverlostEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("Everlost");
	}
}
