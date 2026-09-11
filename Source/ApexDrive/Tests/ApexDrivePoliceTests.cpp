// ApexDrivePoliceTests.cpp - Automation tests for Step 9 police & events.
// Location: Source/ApexDrive/Tests/ApexDrivePoliceTests.cpp
//
// World-free tests (Steps 2-8 policy): wanted heat/levels/decay, police
// transitions, config validation, event-def validation. Live pursuits,
// traffic reaction and district runs stay in Tests/Step9_TestPlan.md.
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#include "Police/ADPoliceTypes.h"
#include "Police/ADPoliceConfigDataAsset.h"
#include "Police/ADWantedSystem.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	UADPoliceConfigDataAsset* MakeTestConfig(UObject* Outer)
	{
		UADPoliceConfigDataAsset* Config = NewObject<UADPoliceConfigDataAsset>(Outer);
		Config->EnsureDefaultContent();
		return Config;
	}

	UADWantedSystem* MakeWanted(UObject* Outer)
	{
		UADPoliceConfigDataAsset* Config = MakeTestConfig(Outer);
		UADWantedSystem* Wanted = NewObject<UADWantedSystem>(Outer);
		Wanted->Initialize(Config->WantedLevels, Config->SuspicionThreshold, Config->ClearCooldownSeconds);
		return Wanted;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADPoliceTransitionTable,
	"ApexDrive.Police.State Transition Table",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADPoliceTransitionTable::RunTest(const FString& Parameters)
{
	TestTrue("Inactive -> Patrol", ADPoliceCanTransition(EADPoliceState::Inactive, EADPoliceState::Patrol));
	TestTrue("Patrol -> Pursuit", ADPoliceCanTransition(EADPoliceState::Patrol, EADPoliceState::Pursuit));
	TestTrue("Patrol -> Investigate", ADPoliceCanTransition(EADPoliceState::Patrol, EADPoliceState::Investigate));
	TestTrue("Pursuit -> Search", ADPoliceCanTransition(EADPoliceState::Pursuit, EADPoliceState::Search));
	TestTrue("Search -> Pursuit (reacquire)", ADPoliceCanTransition(EADPoliceState::Search, EADPoliceState::Pursuit));
	TestTrue("Search -> Returning", ADPoliceCanTransition(EADPoliceState::Search, EADPoliceState::Returning));
	TestTrue("Returning -> Patrol", ADPoliceCanTransition(EADPoliceState::Returning, EADPoliceState::Patrol));

	TestFalse("Inactive -> Pursuit rejected", ADPoliceCanTransition(EADPoliceState::Inactive, EADPoliceState::Pursuit));
	TestFalse("Patrol -> Search rejected", ADPoliceCanTransition(EADPoliceState::Patrol, EADPoliceState::Search));
	TestFalse("Pursuit -> Patrol rejected", ADPoliceCanTransition(EADPoliceState::Pursuit, EADPoliceState::Patrol));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADPoliceWantedEscalation,
	"ApexDrive.Police.Wanted Escalation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADPoliceWantedEscalation::RunTest(const FString& Parameters)
{
	UADWantedSystem* Wanted = MakeWanted(GetTransientPackage());
	TestEqual("Starts Clear", Wanted->GetWantedState(), EADWantedState::Clear);
	TestEqual("Starts level 0", Wanted->GetWantedLevel(), 0);

	FADIncidentReport Minor;
	Minor.Type = EADIncidentType::DangerousDriving;
	Minor.HeatAmount = 12.0f;
	Minor.bPlayerInvolved = true;
	Wanted->ReportIncident(Minor);
	TestEqual("Minor incident -> Suspicious", Wanted->GetWantedState(), EADWantedState::Suspicious);

	FADIncidentReport Major;
	Major.Type = EADIncidentType::Collision;
	Major.HeatAmount = 30.0f;
	Major.bPlayerInvolved = true;
	Wanted->ReportIncident(Major);
	TestEqual("Crossing L1 -> Wanted", Wanted->GetWantedState(), EADWantedState::Wanted);
	TestEqual("Level 1 active", Wanted->GetWantedLevel(), 1);
	TestEqual("One pursuer budgeted", Wanted->GetMaxPursuers(), 1);

	Wanted->AddHeat(40.0f);
	TestEqual("Crossing L2 -> level 2", Wanted->GetWantedLevel(), 2);
	TestEqual("Two pursuers budgeted", Wanted->GetMaxPursuers(), 2);

	// AI-on-AI incidents never touch player heat.
	FADIncidentReport Ambient;
	Ambient.Type = EADIncidentType::Collision;
	Ambient.HeatAmount = 50.0f;
	Ambient.bPlayerInvolved = false;
	const float Before = Wanted->GetHeat();
	Wanted->ReportIncident(Ambient);
	TestEqual("Ambient incident ignored", Wanted->GetHeat(), Before);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADPoliceWantedCooldown,
	"ApexDrive.Police.Wanted Search And Cooldown",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADPoliceWantedCooldown::RunTest(const FString& Parameters)
{
	UADWantedSystem* Wanted = MakeWanted(GetTransientPackage());
	Wanted->ForceHeat(60.0f); // Level 2, visible.
	TestEqual("Wanted at L2", Wanted->GetWantedLevel(), 2);

	// Lose visual: search clock (30 s at L2) runs, then CoolingDown.
	Wanted->Update(29.0f, false);
	TestTrue("Still hot before search budget", Wanted->GetHeat() > 0.0f);
	Wanted->Update(2.0f, false);
	TestEqual("Search expiry -> CoolingDown", Wanted->GetWantedState(), EADWantedState::CoolingDown);

	// Cooldown gate (8 s) then decay at 1.5/s: 60 heat needs 40 s + gate.
	Wanted->Update(8.0f, false);
	const float HeatAfterGate = Wanted->GetHeat();
	TestTrue("Decay after gate", HeatAfterGate < 60.0f);
	Wanted->Update(60.0f, false);
	TestEqual("Drained -> Clear", Wanted->GetWantedState(), EADWantedState::Clear);
	TestEqual("Level back to 0", Wanted->GetWantedLevel(), 0);

	// Reacquire mid-search returns to Wanted without new incidents.
	Wanted->ForceHeat(30.0f);
	Wanted->Update(5.0f, false);
	Wanted->Update(0.5f, true);
	TestEqual("Reacquire -> Wanted", Wanted->GetWantedState(), EADWantedState::Wanted);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADPoliceConfigValidation,
	"ApexDrive.Police.Config Validation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADPoliceConfigValidation::RunTest(const FString& Parameters)
{
	UADPoliceConfigDataAsset* Valid = MakeTestConfig(GetTransientPackage());
	FString Error;
	TestTrue("Default content validates", Valid->ValidateConfig(Error));

	UADPoliceConfigDataAsset* BadHysteresis = MakeTestConfig(GetTransientPackage());
	BadHysteresis->LoseSightRadiusCM = BadHysteresis->SightRadiusCM - 1.0f;
	TestFalse("Inverted sight radii fail", BadHysteresis->ValidateConfig(Error));

	UADPoliceConfigDataAsset* BadLevels = MakeTestConfig(GetTransientPackage());
	BadLevels->WantedLevels[1].HeatRequired = BadLevels->WantedLevels[0].HeatRequired;
	TestFalse("Non-ascending levels fail", BadLevels->ValidateConfig(Error));

	UADPoliceConfigDataAsset* BadEvents = MakeTestConfig(GetTransientPackage());
	BadEvents->EventDefs[1].EventID = BadEvents->EventDefs[0].EventID;
	TestFalse("Duplicate EventIDs fail", BadEvents->ValidateConfig(Error));

	UADPoliceConfigDataAsset* BadCap = MakeTestConfig(GetTransientPackage());
	BadCap->MaxActivePolice = BadCap->PatrolCount - 1;
	TestFalse("Cap below patrol fails", BadCap->ValidateConfig(Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADPolicePursuitBudgets,
	"ApexDrive.Police.Pursuit Budgets Per Level",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADPolicePursuitBudgets::RunTest(const FString& Parameters)
{
	UADWantedSystem* Wanted = MakeWanted(GetTransientPackage());
	TestEqual("No pursuers while Clear", Wanted->GetMaxPursuers(), 0);

	Wanted->ForceHeat(25.0f);
	TestEqual("L1 budgets 1", Wanted->GetMaxPursuers(), 1);
	TestTrue("L1 search budget positive", Wanted->GetSearchDuration() > 0.0f);

	Wanted->ForceHeat(80.0f);
	TestEqual("L3 budgets 3", Wanted->GetMaxPursuers(), 3);

	Wanted->ResetWanted();
	TestEqual("Reset clears level", Wanted->GetWantedLevel(), 0);
	TestEqual("Reset clears pursuers", Wanted->GetMaxPursuers(), 0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
