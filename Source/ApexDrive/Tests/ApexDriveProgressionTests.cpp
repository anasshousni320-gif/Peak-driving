// ApexDriveProgressionTests.cpp - Automation tests for Step 10 progression.
// Location: Source/ApexDrive/Tests/ApexDriveProgressionTests.cpp
//
// World-free tests (Steps 2-9 policy): XP/levels, unlocks, economy, ownership,
// upgrade validation + modifier math, customization, save-record sanitizing.
// Slot IO, spawning and district runs stay in Tests/Step10_TestPlan.md
// (bAutoSave stays off here: no test may touch the save slot).
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#include "Progression/ADProgressionTypes.h"
#include "Progression/ADProgressionConfigDataAsset.h"
#include "Progression/ADPlayerProgression.h"
#include "Progression/ADEconomy.h"
#include "Progression/ADVehicleOwnership.h"
#include "Progression/ADVehicleUpgrades.h"
#include "Progression/ADVehicleCustomization.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	UADProgressionConfigDataAsset* MakeProgressionConfig(UObject* Outer)
	{
		UADProgressionConfigDataAsset* Config = NewObject<UADProgressionConfigDataAsset>(Outer);
		Config->XPForLevel = { 100, 250, 500 };
		Config->StartingMoney = 2000;
		Config->MaxMoney = 100000;
		Config->MaxOwnedVehicles = 3;
		Config->SellRefundFraction = 0.5f;

		FADUnlockDef LevelUnlock;
		LevelUnlock.UnlockID = TEXT("UNLOCK_GARAGE_2");
		LevelUnlock.UnlockType = EADUnlockType::Garage;
		LevelUnlock.RequiredLevel = 2;
		Config->UnlockDefs.Add(LevelUnlock);

		FADUnlockDef MissionUnlock;
		MissionUnlock.UnlockID = TEXT("UNLOCK_SPORTS");
		MissionUnlock.UnlockType = EADUnlockType::Vehicle;
		MissionUnlock.RequiredLevel = 1;
		MissionUnlock.RequiredMissionID = TEXT("MISSION_DRIVE_001");
		Config->UnlockDefs.Add(MissionUnlock);

		FADVehicleCatalogEntry Sedan;
		Sedan.VehicleID = TEXT("VEH_SEDAN");
		Sedan.Price = 1000;
		Config->VehicleCatalog.Add(Sedan);

		FADUpgradeDef Engine1;
		Engine1.UpgradeID = TEXT("ENG_1");
		Engine1.Slot = EADUpgradeSlot::Engine;
		Engine1.Level = 1;
		Engine1.Cost = 500;
		Engine1.Modifiers.EngineMult = 1.1f;
		Config->UpgradeCatalog.Add(Engine1);

		FADUpgradeDef Engine2;
		Engine2.UpgradeID = TEXT("ENG_2");
		Engine2.Slot = EADUpgradeSlot::Engine;
		Engine2.Level = 2;
		Engine2.Cost = 1000;
		Engine2.Modifiers.EngineMult = 1.25f;
		Config->UpgradeCatalog.Add(Engine2);

		FADCustomizationPreset Preset;
		Preset.PresetID = TEXT("PRESET_STREET");
		Preset.PaintColor = FLinearColor::Red;
		Preset.WheelOption = TEXT("WHEEL_SPORT");
		Config->WheelOptions.Add(TEXT("WHEEL_SPORT"));
		Config->Presets.Add(Preset);
		return Config;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADProgressionConfigValidation,
	"ApexDrive.Progression.Config Validation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADProgressionConfigValidation::RunTest(const FString& Parameters)
{
	UADProgressionConfigDataAsset* Valid = MakeProgressionConfig(GetTransientPackage());
	FString Error;
	TestTrue("Valid config passes", Valid->ValidateConfig(Error));

	UADProgressionConfigDataAsset* BadCurve = MakeProgressionConfig(GetTransientPackage());
	BadCurve->XPForLevel = { 250, 100 };
	TestFalse("Non-ascending curve fails", BadCurve->ValidateConfig(Error));

	UADProgressionConfigDataAsset* BadStarter = MakeProgressionConfig(GetTransientPackage());
	BadStarter->StarterVehicleID = TEXT("VEH_MISSING");
	TestFalse("Unknown starter fails", BadStarter->ValidateConfig(Error));

	UADProgressionConfigDataAsset* BadUpgrade = MakeProgressionConfig(GetTransientPackage());
	BadUpgrade->UpgradeCatalog[1].UpgradeID = TEXT("ENG_1");
	TestFalse("Duplicate upgrade IDs fail", BadUpgrade->ValidateConfig(Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADProgressionXPLevels,
	"ApexDrive.Progression.XP And Levels",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADProgressionXPLevels::RunTest(const FString& Parameters)
{
	UADProgressionConfigDataAsset* Config = MakeProgressionConfig(GetTransientPackage());
	UADPlayerProgression* Prog = NewObject<UADPlayerProgression>(GetTransientPackage());
	Prog->Initialize(Config);

	TestEqual("Starts at level 1", Prog->GetPlayerLevel(), 1);
	TestEqual("Next costs 100", Prog->GetXPForNextLevel(), 100);

	const int32 Gained = Prog->AddXP(300, EADProgressionSource::Mission);
	TestEqual("300 XP gains 2 levels", Gained, 2);
	TestEqual("Level 3 at 300 XP", Prog->GetPlayerLevel(), 3);
	TestTrue("Level-2 unlock earned", Prog->HasUnlock(TEXT("UNLOCK_GARAGE_2")));
	TestFalse("Mission unlock still locked", Prog->HasUnlock(TEXT("UNLOCK_SPORTS")));

	TestTrue("Mission completion records", Prog->RecordMissionCompleted(TEXT("MISSION_DRIVE_001")));
	TestTrue("Mission unlock earned", Prog->HasUnlock(TEXT("UNLOCK_SPORTS")));
	TestFalse("Duplicate record rejected", Prog->RecordMissionCompleted(TEXT("MISSION_DRIVE_001")));

	TestEqual("Invalid XP ignored", Prog->AddXP(-50, EADProgressionSource::Debug), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADProgressionEconomy,
	"ApexDrive.Progression.Economy Validation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADProgressionEconomy::RunTest(const FString& Parameters)
{
	UADEconomy* Economy = NewObject<UADEconomy>(GetTransientPackage());
	Economy->Initialize(2000, 100000);

	TestEqual("Overspend rejected", Economy->Spend(2500), EADTransactionResult::InsufficientFunds);
	TestEqual("Balance untouched", Economy->GetBalance(), 2000);
	TestEqual("Negative earn rejected", Economy->Earn(-10), EADTransactionResult::InvalidAmount);
	TestEqual("Valid spend works", Economy->Spend(500), EADTransactionResult::Success);
	TestEqual("Balance 1500", Economy->GetBalance(), 1500);
	TestFalse("Cannot afford 2000", Economy->CanAfford(2000));

	Economy->LoadState(99999);
	TestEqual("Over-cap earn caps", Economy->Earn(5000), EADTransactionResult::LimitReached);
	TestEqual("Capped at max", Economy->GetBalance(), 100000);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADProgressionOwnership,
	"ApexDrive.Progression.Ownership",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADProgressionOwnership::RunTest(const FString& Parameters)
{
	UADVehicleOwnership* Ownership = NewObject<UADVehicleOwnership>(GetTransientPackage());
	Ownership->Initialize(2);

	const FGuid A = Ownership->AcquireVehicle(TEXT("VEH_SEDAN"));
	const FGuid B = Ownership->AcquireVehicle(TEXT("VEH_SEDAN"));
	TestTrue("Two acquisitions fit", A.IsValid() && B.IsValid());
	TestFalse("Third exceeds capacity", Ownership->AcquireVehicle(TEXT("VEH_SEDAN")).IsValid());
	TestTrue("First is active", Ownership->GetActiveInstanceID() == A);
	TestTrue("Switch active works", Ownership->SetActiveVehicle(B));
	TestTrue("Remove works", Ownership->RemoveVehicle(A));
	TestTrue("Active untouched by other removal", Ownership->GetActiveInstanceID() == B);
	TestTrue("Removing active falls back", Ownership->RemoveVehicle(B));
	TestFalse("Active invalid when empty", Ownership->GetActiveInstanceID().IsValid());

	// Save restore drops invalid records and re-seats the active pointer.
	FADOwnedVehicle Good;
	Good.InstanceID = FGuid::NewGuid();
	Good.VehicleID = TEXT("VEH_SEDAN");
	FADOwnedVehicle Bad; // Invalid: empty GUID + no VehicleID.
	Ownership->LoadState({ Good, Bad }, FGuid());
	TestEqual("Invalid record dropped", Ownership->GetOwnedCount(), 1);
	TestTrue("Active re-seated", Ownership->GetActiveInstanceID() == Good.InstanceID);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADProgressionUpgrades,
	"ApexDrive.Progression.Upgrade Validation And Modifiers",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADProgressionUpgrades::RunTest(const FString& Parameters)
{
	UADProgressionConfigDataAsset* Config = MakeProgressionConfig(GetTransientPackage());
	UADVehicleUpgrades* Upgrades = NewObject<UADVehicleUpgrades>(GetTransientPackage());
	Upgrades->Initialize(Config->UpgradeCatalog);

	const FGuid Car = FGuid::NewGuid();
	TSet<FName> NoUnlocks;
	FString Error;
	TestFalse("L2 without L1 rejected",
		Upgrades->CanInstall(TEXT("ENG_2"), Car, 5, NoUnlocks, Error));
	TestTrue("L1 installs clean",
		Upgrades->CanInstall(TEXT("ENG_1"), Car, 5, NoUnlocks, Error));
	TestTrue("L1 install works", Upgrades->InstallUpgrade(TEXT("ENG_1"), Car));
	TestTrue("L2 now allowed",
		Upgrades->CanInstall(TEXT("ENG_2"), Car, 5, NoUnlocks, Error));
	TestTrue("L2 install works", Upgrades->InstallUpgrade(TEXT("ENG_2"), Car));

	const FADVehicleStatModifiers Combined = Upgrades->GetCombinedModifiers(Car);
	TestTrue("L2 replaces L1 (1.25, not 1.375)",
		FMath::IsNearlyEqual(Combined.EngineMult, 1.25f));
	TestTrue("Untouched axes stay stock", FMath::IsNearlyEqual(Combined.BrakeMult, 1.0f));

	TestTrue("Removal works", Upgrades->RemoveUpgrade(TEXT("ENG_2"), Car));
	TestTrue("Restored to L1 effect",
		FMath::IsNearlyEqual(Upgrades->GetCombinedModifiers(Car).EngineMult, 1.1f));

	// Save records drop unknown IDs.
	FADInstalledUpgradeRecord Record;
	Record.InstanceID = Car;
	Record.UpgradeIDs = { TEXT("ENG_1"), TEXT("UPGRADE_MISSING") };
	Upgrades->LoadRecords({ Record });
	TestEqual("Unknown upgrade dropped",
		Upgrades->GetInstalledUpgrades(Car).Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADProgressionCustomization,
	"ApexDrive.Progression.Customization",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADProgressionCustomization::RunTest(const FString& Parameters)
{
	UADProgressionConfigDataAsset* Config = MakeProgressionConfig(GetTransientPackage());
	UADVehicleCustomization* Custom = NewObject<UADVehicleCustomization>(GetTransientPackage());
	Custom->Initialize(Config->PaintPalette, Config->WheelOptions, Config->BodyKitOptions, Config->Presets);

	const FGuid Car = FGuid::NewGuid();
	FString Error;
	TestFalse("Unknown wheels rejected",
		Custom->SetWheels(Car, TEXT("WHEEL_MISSING"), Error));
	TestTrue("Preset applies", Custom->ApplyPreset(Car, TEXT("PRESET_STREET"), Error));

	FADVehicleCustomization Record;
	TestTrue("Record readable", Custom->GetCustomization(Car, Record));
	TestTrue("Preset paint stored", Record.PaintColor == FLinearColor::Red);
	TestTrue("Preset wheels stored", Record.WheelOption == TEXT("WHEEL_SPORT"));
	TestFalse("Unknown preset rejected",
		Custom->ApplyPreset(Car, TEXT("PRESET_MISSING"), Error));

	Custom->RemoveForInstance(Car);
	TestFalse("Record gone after remove", Custom->GetCustomization(Car, Record));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
