// ApexDriveReleaseTests.cpp - Automation tests for Step 12 hardening.
// Location: Source/ApexDrive/Tests/ApexDriveReleaseTests.cpp
//
// World-free tests: settings clamping, save-record sanitize, modifier math,
// save-version contract. Slot IO, packaging and district runs stay in
// Tests/Step12_TestPlan.md.
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#include "Core/ADGameUserSettings.h"
#include "Core/ADVehicleModifiers.h"
#include "Progression/ADProgressionManager.h"
#include "Progression/ADProgressionTypes.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADReleaseSettingsClamp,
	"ApexDrive.Release.Settings Clamping",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADReleaseSettingsClamp::RunTest(const FString& Parameters)
{
	UADGameUserSettings* Settings = NewObject<UADGameUserSettings>(GetTransientPackage());
	TestNotNull("Settings created", Settings);
	if (!Settings)
	{
		return false;
	}
	Settings->SetMasterVolume(2.0f);
	TestEqual("Master clamps to 1", Settings->GetMasterVolume(), 1.0f);
	Settings->SetMasterVolume(-1.0f);
	TestEqual("Master clamps to 0", Settings->GetMasterVolume(), 0.0f);
	Settings->SetMusicVolume(0.5f);
	TestEqual("Music stores", Settings->GetMusicVolume(), 0.5f);
	TestTrue("Camera range documented", UADGameUserSettings::IsValidVehicleCameraModeValue(4));
	TestFalse("Camera range rejects 5", UADGameUserSettings::IsValidVehicleCameraModeValue(5));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADReleaseSaveSanitize,
	"ApexDrive.Release.Save Sanitize And Version",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADReleaseSaveSanitize::RunTest(const FString& Parameters)
{
	TestEqual("Save version is v1", AADProgressionManager::ProgressionSaveVersion, 1);

	FADVehicleCatalogEntry Sedan;
	Sedan.VehicleID = TEXT("VEH_SEDAN");
	FADOwnedVehicle Good;
	Good.InstanceID = FGuid::NewGuid();
	Good.VehicleID = TEXT("VEH_SEDAN");
	FADOwnedVehicle Unknown;
	Unknown.InstanceID = FGuid::NewGuid();
	Unknown.VehicleID = TEXT("VEH_REMOVED_DLC");
	FADOwnedVehicle Invalid; // Empty GUID + no ID.

	const TArray<FADOwnedVehicle> Clean = AADProgressionManager::FilterOwnedVehicles(
		{ Good, Unknown, Invalid }, { Sedan });
	TestEqual("Only known-valid survives", Clean.Num(), 1);
	TestTrue("Survivor is the sedan", Clean[0].VehicleID == TEXT("VEH_SEDAN"));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADReleaseModifierMath,
	"ApexDrive.Release.Modifier Identity And Stacking",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADReleaseModifierMath::RunTest(const FString& Parameters)
{
	FADVehicleStatModifiers Stock;
	TestTrue("Default set is stock", Stock.IsStock());

	FADVehicleStatModifiers A;
	A.EngineMult = 1.1f;
	A.BrakeMult = 0.9f;
	FADVehicleStatModifiers B;
	B.EngineMult = 1.2f;
	B.TopSpeedMult = 1.05f;
	A.CombineWith(B);
	TestTrue("Engine stacks multiplicatively", FMath::IsNearlyEqual(A.EngineMult, 1.32f));
	TestTrue("Brake untouched by B", FMath::IsNearlyEqual(A.BrakeMult, 0.9f));
	TestTrue("Top speed picked up", FMath::IsNearlyEqual(A.TopSpeedMult, 1.05f));
	TestTrue("Grip stays stock", FMath::IsNearlyEqual(A.GripMult, 1.0f));
	TestFalse("Combined is not stock", A.IsStock());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
