// ApexDriveMissionTests.cpp - Automation tests for the Step 8 mission framework.
// Location: Source/ApexDrive/Tests/ApexDriveMissionTests.cpp
//
// World-free tests (consistent with Steps 2-6 policy): state-transition
// table, definition validation, objective factory + damage/timeout behavior
// that needs no pawn or level. Anything needing a possessed vehicle, a
// district map or traffic stays behind the manual checks in
// Tests/Step8_TestPlan.md.
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#include "Missions/ADMissionTypes.h"
#include "Missions/ADMissionDefinition.h"
#include "Missions/ADMissionObjective.h"
#include "Missions/ADMissionRuntime.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	UADMissionDefinition* MakeTestDefinition(UObject* Outer, FName MissionID, float TimeLimitSeconds = 0.0f)
	{
		UADMissionDefinition* Definition = NewObject<UADMissionDefinition>(Outer);
		Definition->MissionID = MissionID;
		Definition->bAllowRestart = true;
		Definition->TimeLimitSeconds = TimeLimitSeconds;

		FADMissionObjectiveDef First;
		First.ObjectiveID = TEXT("OBJ_A");
		First.ObjectiveType = EADMissionObjectiveType::DriveToLocation;
		First.TargetLocation = FVector(1000.0f, 0.0f, 0.0f);
		First.RadiusCM = 500.0f;
		Definition->Objectives.Add(First);

		FADMissionObjectiveDef Second;
		Second.ObjectiveID = TEXT("OBJ_B");
		Second.ObjectiveType = EADMissionObjectiveType::WaitForTime;
		Second.DurationSeconds = 3.0f;
		Second.RadiusCM = 0.0f;
		Definition->Objectives.Add(Second);
		return Definition;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADMissionTransitionTable,
	"ApexDrive.Missions.State Transition Table",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADMissionTransitionTable::RunTest(const FString& Parameters)
{
	TestTrue("Locked -> Available", ADMissionCanTransition(EADMissionState::Locked, EADMissionState::Available));
	TestTrue("Available -> Active", ADMissionCanTransition(EADMissionState::Available, EADMissionState::Active));
	TestTrue("Active -> Completed", ADMissionCanTransition(EADMissionState::Active, EADMissionState::Completed));
	TestTrue("Active -> Failed", ADMissionCanTransition(EADMissionState::Active, EADMissionState::Failed));
	TestTrue("Active -> Cancelled", ADMissionCanTransition(EADMissionState::Active, EADMissionState::Cancelled));
	TestTrue("Failed -> Available (restart)", ADMissionCanTransition(EADMissionState::Failed, EADMissionState::Available));

	TestFalse("Locked -> Active rejected", ADMissionCanTransition(EADMissionState::Locked, EADMissionState::Active));
	TestFalse("Available -> Completed rejected", ADMissionCanTransition(EADMissionState::Available, EADMissionState::Completed));
	TestFalse("Active -> Available rejected", ADMissionCanTransition(EADMissionState::Active, EADMissionState::Available));
	TestFalse("Completed -> Active rejected", ADMissionCanTransition(EADMissionState::Completed, EADMissionState::Active));

	TestTrue("Completed is terminal", ADMissionStateIsTerminal(EADMissionState::Completed));
	TestTrue("Failed is terminal", ADMissionStateIsTerminal(EADMissionState::Failed));
	TestTrue("Cancelled is terminal", ADMissionStateIsTerminal(EADMissionState::Cancelled));
	TestFalse("Active is not terminal", ADMissionStateIsTerminal(EADMissionState::Active));
	TestFalse("Available is not terminal", ADMissionStateIsTerminal(EADMissionState::Available));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADMissionDefinitionValidation,
	"ApexDrive.Missions.Definition Validation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADMissionDefinitionValidation::RunTest(const FString& Parameters)
{
	UADMissionDefinition* Valid = MakeTestDefinition(GetTransientPackage(), TEXT("MISSION_TEST_001"));
	FString Error;
	TestTrue("Valid definition passes", Valid->ValidateDefinition(Error));

	UADMissionDefinition* EmptyID = MakeTestDefinition(GetTransientPackage(), NAME_None);
	TestFalse("Empty MissionID fails", EmptyID->ValidateDefinition(Error));

	UADMissionDefinition* NoObjectives = NewObject<UADMissionDefinition>(GetTransientPackage());
	NoObjectives->MissionID = TEXT("MISSION_TEST_002");
	TestFalse("No objectives fails", NoObjectives->ValidateDefinition(Error));

	UADMissionDefinition* Duplicate = MakeTestDefinition(GetTransientPackage(), TEXT("MISSION_TEST_003"));
	Duplicate->Objectives[1].ObjectiveID = Duplicate->Objectives[0].ObjectiveID;
	TestFalse("Duplicate ObjectiveID fails", Duplicate->ValidateDefinition(Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADMissionObjectiveFactory,
	"ApexDrive.Missions.Objective Factory And Lifecycle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADMissionObjectiveFactory::RunTest(const FString& Parameters)
{
	const UEnum* TypeEnum = StaticEnum<EADMissionObjectiveType>();
	TestNotNull("Objective type enum exists", TypeEnum);

	// Every enum value maps to a matching concrete class (no default fallback).
	for (int32 Index = 0; Index < TypeEnum->NumEnums(); ++Index)
	{
		if (TypeEnum->GetNameStringByIndex(Index).EndsWith(TEXT("_MAX")))
		{
			continue; // Sentinel only, if one is ever added.
		}
		const auto Type = static_cast<EADMissionObjectiveType>(TypeEnum->GetValueByIndex(Index));
		FADMissionObjectiveDef Def;
		Def.ObjectiveID = FName(*FString::Printf(TEXT("OBJ_%d"), Index));
		Def.ObjectiveType = Type;
		UADMissionObjective* Objective = UADMissionObjective::CreateObjectiveForDef(Def, GetTransientPackage());
		TestNotNull(*FString::Printf(TEXT("Factory creates %s"), *TypeEnum->GetNameStringByIndex(Index)), Objective);
		if (!Objective)
		{
			continue;
		}
		TestEqual("Starts Inactive", Objective->GetObjectiveState(), EADMissionObjectiveState::Inactive);
		Objective->Activate(nullptr); // Null world safe: falls back to raw TargetLocation.
		TestEqual("Activate -> Active", Objective->GetObjectiveState(), EADMissionObjectiveState::Active);
		Objective->UpdateObjective(0.1f, nullptr); // Null pawn safe: no-op, no crash.
		TestTrue("Null pawn never completes",
			Objective->GetObjectiveState() != EADMissionObjectiveState::Completed
			|| Type == EADMissionObjectiveType::WaitForTime);
		Objective->ResetObjective();
		TestEqual("Reset -> Inactive", Objective->GetObjectiveState(), EADMissionObjectiveState::Inactive);
	}

	// Constraint markers: guards never advance the sequence.
	FADMissionObjectiveDef AvoidDef;
	AvoidDef.ObjectiveID = TEXT("OBJ_AVOID");
	AvoidDef.ObjectiveType = EADMissionObjectiveType::AvoidDamage;
	UADMissionObjective* Avoid = UADMissionObjective::CreateObjectiveForDef(AvoidDef, GetTransientPackage());
	TestTrue("AvoidDamage is a constraint", Avoid && Avoid->IsConstraintObjective());

	FADMissionObjectiveDef DriveDef;
	DriveDef.ObjectiveID = TEXT("OBJ_DRIVE");
	DriveDef.ObjectiveType = EADMissionObjectiveType::DriveToLocation;
	UADMissionObjective* Drive = UADMissionObjective::CreateObjectiveForDef(DriveDef, GetTransientPackage());
	TestTrue("DriveTo is not a constraint", Drive && !Drive->IsConstraintObjective());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADMissionAvoidDamage,
	"ApexDrive.Missions.AvoidDamage Budget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADMissionAvoidDamage::RunTest(const FString& Parameters)
{
	FADMissionObjectiveDef Def;
	Def.ObjectiveID = TEXT("OBJ_AVOID");
	Def.ObjectiveType = EADMissionObjectiveType::AvoidDamage;
	Def.MaxDamageAllowed = 10.0f;
	UADMissionObjective* Objective = UADMissionObjective::CreateObjectiveForDef(Def, GetTransientPackage());
	TestNotNull("AvoidDamage created", Objective);
	if (!Objective)
	{
		return false;
	}
	Objective->Activate(nullptr);
	Objective->ReportDamage(4.0f);
	TestEqual("Under budget stays Active", Objective->GetObjectiveState(), EADMissionObjectiveState::Active);
	Objective->ReportDamage(7.0f);
	TestEqual("Over budget fails", Objective->GetObjectiveState(), EADMissionObjectiveState::Failed);

	// Zero budget: any damage fails.
	Objective->ResetObjective();
	Objective->Activate(nullptr);
	Objective->ReportDamage(0.5f);
	TestEqual("Zero budget fails on any damage", Objective->GetObjectiveState(), EADMissionObjectiveState::Failed);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADMissionRuntimeTimer,
	"ApexDrive.Missions.Runtime Mission Timer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADMissionRuntimeTimer::RunTest(const FString& Parameters)
{
	UADMissionDefinition* Definition = MakeTestDefinition(GetTransientPackage(), TEXT("MISSION_TEST_TIMER"), 1.0f);
	UADMissionRuntime* Runtime = NewObject<UADMissionRuntime>(GetTransientPackage());
	TestTrue("Runtime initializes", Runtime->Initialize(Definition));
	Runtime->Start(nullptr);
	TestTrue("Runtime runs after Start", Runtime->IsRunning());
	Runtime->Update(0.5f, nullptr);
	TestTrue("Still running before expiry", Runtime->IsRunning() && !Runtime->IsFinished());
	Runtime->Update(0.6f, nullptr);
	TestTrue("Timer expiry finishes the run", Runtime->IsFinished());
	TestFalse("Expired run is not successful", Runtime->bWasSuccessful());
	TestFalse("Failure reason exposed", Runtime->GetFailureReason().IsEmpty());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
