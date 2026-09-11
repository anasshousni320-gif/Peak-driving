// ApexDrive.Target.cs - Game target (Development Game, Test, Shipping).
// Location: Source/ApexDrive.Target.cs
using UnrealBuildTool;
using System.Collections.Generic;

public class ApexDriveTarget : TargetRules
{
	public ApexDriveTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;

		// UE 5.3 default rule set and include order. Pinning these explicitly
		// keeps the build deterministic if the engine version changes later.
		DefaultBuildSettings = BuildSettingsVersion.V5;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_3;

		ExtraModuleNames.Add("ApexDrive");
	}
}
