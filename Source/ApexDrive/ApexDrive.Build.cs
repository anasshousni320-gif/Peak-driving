// ApexDrive.Build.cs - Build rules for the ApexDrive primary game module.
// Location: Source/ApexDrive/ApexDrive.Build.cs
using UnrealBuildTool;

public class ApexDrive : ModuleRules
{
	public ApexDrive(ReadOnlyTargetRules Target) : base(Target)
	{
		// Explicit-or-shared PCHs is the UE5 default and keeps compile times sane.
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// Runtime-facing modules used in headers. Kept minimal; add one at a
		// time as features land, never "for later".
		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore"
		});

		// Step 2 additions:
		// - EnhancedInput: UADVehicleInputComponent binds UInputActions.
		// - ChaosVehicles: AADVehicle derives from AWheeledVehiclePawn and uses
		//   UChaosVehicleMovementComponent. (ChaosVehiclesCore is NOT needed -
		//   that module is only for custom vehicle-solver internals.)
		// UDeveloperSettings lives in the Engine module, so no extra dependency
		// is required for UADDeveloperSettings.
		// Step 4 additions:
		// - Niagara: UADVehicleVFXComponent drives placeholder Niagara systems.
		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"EnhancedInput",
			"ChaosVehicles",
			"Niagara"
		});
	}
}
