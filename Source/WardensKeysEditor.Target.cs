using UnrealBuildTool;
using System.Collections.Generic;

public class WardensKeysEditorTarget : TargetRules
{
	public WardensKeysEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("WardensKeys");
	}
}
