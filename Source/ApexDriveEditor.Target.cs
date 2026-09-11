// ApexDriveEditor.Target.cs - Editor target (Development Editor).
// Location: Source/ApexDriveEditor.Target.cs
using UnrealBuildTool;
using System.Collections.Generic;

public class ApexDriveEditorTarget : TargetRules
{
	public ApexDriveEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;

		DefaultBuildSettings = BuildSettingsVersion.V5;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_3;

		ExtraModuleNames.Add("ApexDrive");
	}
}
