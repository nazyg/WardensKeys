using UnrealBuildTool;
using System.Collections.Generic;

public class WardensKeysTarget : TargetRules
{
	public WardensKeysTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("WardensKeys");
	}
}
