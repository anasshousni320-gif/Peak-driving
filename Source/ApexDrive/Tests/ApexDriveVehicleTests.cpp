// ApexDriveVehicleTests.cpp - Automation tests for the Step 2 vehicle foundation.
// Location: Source/ApexDrive/Tests/ApexDriveVehicleTests.cpp
//
// Runs in editor via Window > Test Automation (session "ApexDrive").
// These tests need no world: pure types, defaults, and component math only.
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Misc/CString.h"

#include "Vehicles/ADVehicleTypes.h"
#include "Vehicles/ADVehicleDataAsset.h"
#include "Vehicles/ADVehicleInputComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

// FADVehicleInputState must clamp every member into its contract range.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADVehicleInputState_Clamp,
	"ApexDrive.Vehicle.FADVehicleInputState Clamps Values",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADVehicleInputState_Clamp::RunTest(const FString& Parameters)
{
	FADVehicleInputState State;
	State.Throttle = 42.0f;		// -> 1
	State.Brake = -3.0f;		// -> 0
	State.Steering = 7.5f;		// -> 1
	State.LookInput = FVector2D(-10.0f, 4.0f); // -> (-1, 1)

	State.ClampToValidRange();

	TestEqual("Throttle clamped high", State.Throttle, 1.0f);
	TestEqual("Brake clamped low", State.Brake, 0.0f);
	TestEqual("Steering clamped high", State.Steering, 1.0f);
	TestEqual("LookInput.X clamped low", State.LookInput.X, -1.0f);
	TestEqual("LookInput.Y clamped high", State.LookInput.Y, 1.0f);

	// In-range values must pass through untouched.
	State.Throttle = 0.37f;
	State.ClampToValidRange();
	TestEqual("Throttle preserved", State.Throttle, 0.37f);

	return true;
}

// Reset must zero the state; the data asset must keep sane defaults.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADVehicleFoundation_Defaults,
	"ApexDrive.Vehicle Input Reset And Data Asset Defaults",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADVehicleFoundation_Defaults::RunTest(const FString& Parameters)
{
	// Reset zeroes everything.
	FADVehicleInputState State;
	State.Throttle = 1.0f;
	State.Steering = -1.0f;
	State.bHandbrake = true;
	State.Reset();
	TestEqual("Reset throttle", State.Throttle, 0.0f);
	TestEqual("Reset steering", State.Steering, 0.0f);
	TestFalse("Reset handbrake", State.bHandbrake);

	// Data asset defaults exist and respect their declared clamps.
	const UADVehicleDataAsset* Defaults = GetDefault<UADVehicleDataAsset>();
	TestNotNull("Data asset CDO exists", Defaults);
	if (Defaults)
	{
		TestTrue("Mass default positive", Defaults->VehicleMass > 0.0f);
		TestTrue("Steering angle in range", Defaults->MaxSteeringAngle > 0.0f && Defaults->MaxSteeringAngle <= 90.0f);
		TestTrue("Input response positive", Defaults->InputResponseSpeed > 0.0f);
		TestTrue("Steering response positive", Defaults->SteeringResponseSpeed > 0.0f);
	}

	return true;
}

// The component's dead zone must cut small inputs and rescale large ones.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADVehicleInput_DeadZone,
	"ApexDrive.Vehicle Input Component Dead Zone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADVehicleInput_DeadZone::RunTest(const FString& Parameters)
{
	UADVehicleInputComponent* Component = NewObject<UADVehicleInputComponent>(GetTransientPackage());
	TestNotNull("Input component created", Component);
	if (!Component)
	{
		return false;
	}

	// Default DeadZone = 0.15.
	TestEqual("Inside dead zone -> 0", Component->ApplyDeadZone(0.10f), 0.0f);
	TestEqual("Negative inside dead zone -> 0", Component->ApplyDeadZone(-0.10f), 0.0f);
	TestEqual("Boundary -> 0", Component->ApplyDeadZone(0.15f), 0.0f);

	const float ExpectedHalf = (0.5f - 0.15f) / (1.0f - 0.15f); // ~0.4118
	TestTrue("Half input rescaled",
		FMath::IsNearlyEqual(Component->ApplyDeadZone(0.5f), ExpectedHalf, 0.001f));

	const float ExpectedHigh = (0.9f - 0.15f) / (1.0f - 0.15f); // ~0.8824
	TestTrue("High negative input rescaled",
		FMath::IsNearlyEqual(Component->ApplyDeadZone(-0.9f), -ExpectedHigh, 0.001f));

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
