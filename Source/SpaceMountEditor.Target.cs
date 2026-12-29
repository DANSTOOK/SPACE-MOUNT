using UnrealBuildTool;
using System.Collections.Generic;

public class SpaceMountEditorTarget : TargetRules
{
	public SpaceMountEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		ExtraModuleNames.Add("SpaceMount");
	}
}
