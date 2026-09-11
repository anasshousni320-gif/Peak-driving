// ApexDriveCameraTests.cpp - Automation tests for the Step 5 look orbit.
// Location: Source/ApexDrive/Tests/ApexDriveCameraTests.cpp
//
// World-free tests: orbit state math and settings validation only. The
// camera's spring-arm math needs an actor + world and stays behind the
// manual checks in Tests/Step5_TestPlan.md (consistent with Step 4 policy).
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#include "Presentation/ADCameraTypes.h"
#include "Presentation/ADVehicleCameraComponent.h"
#include "Presentation/ADVehicleCameraDataAsset.h"
#include "Core/ADGameUserSettings.h"

#if WITH_DEV_AUTOMATION_TESTS

// The orbit must integrate the pending look axis, clamp to the data-asset
// bounds, and keep the hold timer at zero while input is active.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADCameraLookOrbit_IntegrateAndClamp,
	"ApexDrive.Camera.LookOrbit Integrate And Clamp",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADCameraLookOrbit_IntegrateAndClamp::RunTest(const FString& Parameters)
{
	UADVehicleCameraComponent* Camera = NewObject<UADVehicleCameraComponent>(GetTransientPackage());
	UADVehicleCameraDataAsset* Data = NewObject<UADVehicleCameraDataAsset>(GetTransientPackage());
	TestNotNull("Camera component created", Camera);
	TestNotNull("Camera data asset created", Data);
	if (!Camera || !Data)
	{
		return false;
	}

	Camera->CameraData = Data;
	Data->LookOrbitStrength = 1.0f;
	Data->LookYawRate = 180.0f;
	Data->LookPitchRate = 90.0f;
	Data->MaxOrbitYaw = 90.0f;
	Data->MaxOrbitPitch = 25.0f;

	// Full left deflection, ~4.2 s of integration hits the yaw clamp.
	for (int32 Frame = 0; Frame < 250; ++Frame)
	{
		Camera->ApplyLookInput(FVector2D(-1.0f, 0.0f));
		Camera->UpdateLookOrbit(1.0f / 60.0f);
	}
	const FADLookOrbitState Orbit = Camera->GetLookOrbitState();
	TestEqual("Yaw clamped to +MaxOrbitYaw", Orbit.OrbitYaw, 90.0f);
	TestTrue("Orbit held while input active", Orbit.bLookHeld);
	TestEqual("Hold timer reset by input", Orbit.SecondsSinceInput, 0.0f);

	// Full down pitch integration clamps at -MaxOrbitPitch.
	for (int32 Frame = 0; Frame < 250; ++Frame)
	{
		Camera->ApplyLookInput(FVector2D(0.0f, -1.0f));
		Camera->UpdateLookOrbit(1.0f / 60.0f);
	}
	TestEqual("Pitch clamped to -MaxOrbitPitch", Camera->GetLookOrbitState().OrbitPitch, -25.0f);

	return true;
}

// Releasing the look input must hold the orbit for LookReturnDelay seconds
// and then blend both offsets back to zero (return-to-follow).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADCameraLookOrbit_ReturnToFollow,
	"ApexDrive.Camera.LookOrbit Returns To Follow Camera",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADCameraLookOrbit_ReturnToFollow::RunTest(const FString& Parameters)
{
	UADVehicleCameraComponent* Camera = NewObject<UADVehicleCameraComponent>(GetTransientPackage());
	UADVehicleCameraDataAsset* Data = NewObject<UADVehicleCameraDataAsset>(GetTransientPackage());
	if (!Camera || !Data)
	{
		return false;
	}

	Camera->CameraData = Data;
	Data->LookOrbitStrength = 1.0f;
	Data->LookYawRate = 180.0f;
	Data->MaxOrbitYaw = 90.0f;
	Data->MaxOrbitPitch = 25.0f;
	Data->LookReturnDelay = 0.75f;
	Data->LookReturnSpeed = 4.0f;

	// Orbit left, then release (empty tick = no pending input).
	Camera->ApplyLookInput(FVector2D(-1.0f, 0.0f));
	Camera->UpdateLookOrbit(1.0f / 60.0f);
	Camera->UpdateLookOrbit(1.0f / 60.0f);

	const float YawAfterRelease = Camera->GetLookOrbitState().OrbitYaw;
	TestTrue("Orbit yaw established before release", YawAfterRelease > 0.0f);

	// During the hold window the offset must not move.
	for (int32 Frame = 0; Frame < 30; ++Frame) // 0.5 s < 0.75 s delay
	{
		Camera->UpdateLookOrbit(1.0f / 60.0f);
	}
	TestEqual("Orbit held during return delay", Camera->GetLookOrbitState().OrbitYaw, YawAfterRelease);

	// After the delay the return blend must pull the yaw back to zero.
	for (int32 Frame = 0; Frame < 300; ++Frame) // 5 s >> return blend time
	{
		Camera->UpdateLookOrbit(1.0f / 60.0f);
	}
	const FADLookOrbitState Returned = Camera->GetLookOrbitState();
	TestTrue("Yaw returned to follow", FMath::IsNearlyZero(Returned.OrbitYaw, 0.01f));
	TestTrue("Pitch returned to follow", FMath::IsNearlyZero(Returned.OrbitPitch, 0.01f));
	TestTrue("IsReturningToFollow reports settled", Returned.IsReturningToFollow());

	return true;
}

// Look input must be ignored entirely when the accessibility/data kill switch
// is off, and when the camera is in a fixed (non-chase) mode.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADCameraLookOrbit_KillSwitchAndFixedModes,
	"ApexDrive.Camera.LookOrbit Kill Switch And Fixed Modes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADCameraLookOrbit_KillSwitchAndFixedModes::RunTest(const FString& Parameters)
{
	UADVehicleCameraComponent* Camera = NewObject<UADVehicleCameraComponent>(GetTransientPackage());
	UADVehicleCameraDataAsset* Data = NewObject<UADVehicleCameraDataAsset>(GetTransientPackage());
	if (!Camera || !Data)
	{
		return false;
	}

	Camera->CameraData = Data;
	Data->LookYawRate = 180.0f;

	// Kill switch: LookOrbitStrength = 0 must veto integration.
	Data->LookOrbitStrength = 0.0f;
	Camera->ApplyLookInput(FVector2D(-1.0f, 0.0f));
	Camera->UpdateLookOrbit(1.0f / 60.0f);
	TestTrue("Kill switch blocks orbit", Camera->GetLookOrbitState().IsReturningToFollow());

	// Fixed mode (Bumper): orbit does not apply.
	Data->LookOrbitStrength = 1.0f;
	Camera->SetCameraMode(EADVehicleCameraMode::Bumper);
	Camera->ApplyLookInput(FVector2D(-1.0f, 0.0f));
	Camera->UpdateLookOrbit(1.0f / 60.0f);
	TestTrue("Fixed mode ignores look input", Camera->GetLookOrbitState().IsReturningToFollow());

	return true;
}

// FADLookOrbitState contract: return detection and reset.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADCameraLookOrbitState_Reset,
	"ApexDrive.Camera.LookOrbitState Reset",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADCameraLookOrbitState_Reset::RunTest(const FString& Parameters)
{
	FADLookOrbitState Orbit;
	Orbit.OrbitYaw = 45.0f;
	Orbit.OrbitPitch = -10.0f;
	Orbit.SecondsSinceInput = 3.0f;
	Orbit.bLookHeld = true;

	TestFalse("Not returning while offset", Orbit.IsReturningToFollow());

	Orbit.Reset();
	TestTrue("Reset clears offsets", Orbit.IsReturningToFollow());
	TestEqual("Reset clears hold timer", Orbit.SecondsSinceInput, 0.0f);
	TestFalse("Reset clears held flag", Orbit.bLookHeld);

	return true;
}

// UADGameUserSettings must reject mode values outside the known range.
// Pure validation only: calling the setter would ApplySettings/SaveSettings
// and write the tester's real GameUserSettings.ini; the persist path is
// covered by the manual checks in Tests/Step5_TestPlan.md (#11).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADCameraSettings_ValidationAndPersistence,
	"ApexDrive.Camera.GameUserSettings Validate And Persist",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADCameraSettings_ValidationAndPersistence::RunTest(const FString& Parameters)
{
	// Documented coupling: Core cannot include the Presentation enum, so the
	// range lives in UADGameUserSettings::AD_MAX_VEHICLE_CAMERA_MODE.
	TestTrue("First mode valid", UADGameUserSettings::IsValidVehicleCameraModeValue(0));
	TestTrue("Last mode valid", UADGameUserSettings::IsValidVehicleCameraModeValue(4));
	TestFalse("Above last mode invalid", UADGameUserSettings::IsValidVehicleCameraModeValue(5));
	TestFalse("Unset sentinel invalid", UADGameUserSettings::IsValidVehicleCameraModeValue(255));

	// First-run default must be "unset" so nothing is restored on a fresh install.
	const UADGameUserSettings* Defaults = GetDefault<UADGameUserSettings>();
	TestNotNull("Settings CDO exists", Defaults);
	if (Defaults)
	{
		TestEqual("CDO default is unset", Defaults->GetVehicleCameraMode(), static_cast<uint8>(255));
	}

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
