using UnrealBuildTool;
using System.Collections.Generic;

public class TamischesUmmerfetznEditorTarget : TargetRules
{
	public TamischesUmmerfetznEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("TamischesUmmerfetzn");
	}
}
