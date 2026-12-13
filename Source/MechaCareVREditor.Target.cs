using UnrealBuildTool;
using System.Collections.Generic;

public class MechaCareVREditorTarget : TargetRules
{
	public MechaCareVREditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("MechaCareVR");
	}
}
