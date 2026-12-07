using UnrealBuildTool;
using System.Collections.Generic;

public class TamischesUmmerfetznTarget : TargetRules
{
	public TamischesUmmerfetznTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("TamischesUmmerfetzn");
	}
}
