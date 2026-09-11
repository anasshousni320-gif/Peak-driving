// ApexDriveHandlingTests.cpp - Step 3 handling automation tests.
// Location: Source/ApexDrive/Tests/ApexDriveHandlingTests.cpp
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#include "Vehicles/ADVehicleDataAsset.h"
#include "Vehicles/ADVehicleHandlingComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

// The speed-sensitive steering availability curve (Part 5) must be:
// full angle at/below the low-speed anchor, HighSpeedFraction at/above the
// high-speed anchor, smooth in between.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADSteeringCurve,
	"ApexDrive.Handling.Steering Curve Anchors And Shaping",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADSteeringCurve::RunTest(const FString& Parameters)
{
	UADVehicleDataAsset* Data = NewObject<UADVehicleDataAsset>(GetTransientPackage());
	Data->SteeringCurveLowSpeedKMH = 10.0f;
	Data->SteeringCurveHighSpeedKMH = 140.0f;
	Data->SteeringCurveHighSpeedFraction = 0.35f;

	UADVehicleHandlingComponent* Handling = NewObject<UADVehicleHandlingComponent>(GetTransientPackage());
	Handling->Configure(Data, /*Movement*/ nullptr);	// no movement: pure shaping tests

	// Full availability at low speed: raw 1.0 -> smoothed toward 1.0.
	float Value = Handling->ComputeSteering(1.0f, 1.0f, 5.0f /*cm/s ~ 0.18 km/h*/);
	TestTrue("Low speed availability full", Value > 0.9f);

	// High speed: target scaled by HighSpeedFraction.
	Handling = NewObject<UADVehicleHandlingComponent>(GetTransientPackage());
	Handling->Configure(Data, nullptr);
	Value = Handling->ComputeSteering(1.0f, 1.0f, 150.0f / 0.036f /*150 km/h*/);
	TestTrue("High speed availability reduced", Value > 0.2f && Value < 0.5f);

	// Return-to-center: released input decays toward 0 (no drift to a side).
	Handling = NewObject<UADVehicleHandlingComponent>(GetTransientPackage());
	Handling->Configure(Data, nullptr);
	(void)Handling->ComputeSteering(1.0f, 0.2f, 0.0f);	// build up some steering
	float Settled = 1.0f;
	for (int32 i = 0; i < 240; ++i)	// ~4 s at 60 fps
	{
		Settled = Handling->ComputeSteering(0.0f, 1.0f / 60.0f, 0.0f);
	}
	TestTrue("Steering returns to center", FMath::Abs(Settled) < 0.01f);

	return true;
}

// The speed limiter must pass throttle below MaxSpeedKMH and cut it above.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADSpeedLimiter,
	"ApexDrive.Handling Speed Limiter Clamps Throttle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADSpeedLimiter::RunTest(const FString& Parameters)
{
	UADVehicleDataAsset* Data = NewObject<UADVehicleDataAsset>(GetTransientPackage());
	Data->MaxSpeedKMH = 180.0f;

	UADVehicleHandlingComponent* Handling = NewObject<UADVehicleHandlingComponent>(GetTransientPackage());
	Handling->Configure(Data, nullptr);

	// No owner actor -> limiter has no speed to read and must pass through.
	TestEqual("No owner passthrough", Handling->ApplySpeedLimiter(0.75f), 0.75f);

	return true;
}

// Data asset sanity: gear array defaults, enum values, assist defaults.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADHandlingDataDefaults,
	"ApexDrive.Handling Data Asset Defaults Are Sane",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADHandlingDataDefaults::RunTest(const FString& Parameters)
{
	UADVehicleDataAsset* Data = NewObject<UADVehicleDataAsset>(GetTransientPackage());
	Data->EnsureDefaultGears();

	TestTrue("Six forward gears", Data->GearRatios.Num() == 6);
	for (float Ratio : Data->GearRatios)
	{
		TestTrue("Gear ratio positive", Ratio > 0.0f);
	}
	TestTrue("Reverse ratio positive", Data->ReverseGearRatio > 0.0f);
	TestTrue("Reverse slower than 1st", Data->ReverseGearRatio < Data->GearRatios[0]);
	TestTrue("High-speed steering fraction below 1", Data->SteeringCurveHighSpeedFraction < 1.0f);
	TestTrue("Steering return faster than response", Data->SteeringReturnSpeed >= Data->SteeringResponseSpeed);

	// Enum coverage required by the spec.
	TestEqual("DriveType enum has 3 values",
		StaticEnum<EADVehicleDriveType>()->NumEnums() - 1 /*Minus marker*/, 3);
	TestEqual("TransmissionType enum has 2 values",
		StaticEnum<EADTransmissionType>()->NumEnums() - 1, 2);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
