// ApexDriveTrafficTests.cpp - Automation tests for the Step 6 traffic system.
// Location: Source/ApexDrive/Tests/ApexDriveTrafficTests.cpp
//
// World-free tests (consistent with Step 4/5 policy): pure math and state
// contracts - turn classification, lane mapping, lane offset conventions,
// command clamping, config sanity. Anything needing a live road graph or
// ticking intersection stays behind the manual checks in
// Tests/Step6_TestPlan.md (no engine world in these tests).
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#include "Traffic/ADTrafficTypes.h"
#include "Traffic/ADRoadGraph.h"
#include "Traffic/ADRoadSegment.h"
#include "Traffic/ADTrafficConfigDataAsset.h"
#include "Core/ADTrafficControllable.h"

#if WITH_DEV_AUTOMATION_TESTS

// Turn classification from incoming/outgoing XY directions (right-hand traffic).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADTrafficTurnClassification,
	"ApexDrive.Traffic.RoadGraph TurnClassification",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADTrafficTurnClassification::RunTest(const FString& Parameters)
{
	const FVector East(1.0f, 0.0f, 0.0f);
	const FVector North(0.0f, 1.0f, 0.0f);
	const FVector West(-1.0f, 0.0f, 0.0f);

	TestEqual("East -> East is Straight", AADRoadGraph::ClassifyTurn(East, East), EADTurnKind::Straight);
	TestEqual("East -> North is Left", AADRoadGraph::ClassifyTurn(East, North), EADTurnKind::Left);
	TestEqual("East -> South is Right", AADRoadGraph::ClassifyTurn(East, -North), EADTurnKind::Right);
	TestEqual("East -> West is UTurn", AADRoadGraph::ClassifyTurn(East, West), EADTurnKind::UTurn);

	return true;
}

// Deterministic lane mapping: straight/right keep the lane, left mirrors it.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADTrafficLaneMapping,
	"ApexDrive.Traffic.RoadGraph MapLaneForTurn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADTrafficLaneMapping::RunTest(const FString& Parameters)
{
	// Two outgoing lanes: straight keeps 0/1, left mirrors 0->1, 1->0.
	TestEqual("Straight keeps lane 0", AADRoadGraph::MapLaneForTurn(EADTurnKind::Straight, 0, 2), 0);
	TestEqual("Straight keeps lane 1", AADRoadGraph::MapLaneForTurn(EADTurnKind::Straight, 1, 2), 1);
	TestEqual("Left mirrors 0 -> 1", AADRoadGraph::MapLaneForTurn(EADTurnKind::Left, 0, 2), 1);
	TestEqual("Left mirrors 1 -> 0", AADRoadGraph::MapLaneForTurn(EADTurnKind::Left, 1, 2), 0);
	TestEqual("Right keeps lane 0", AADRoadGraph::MapLaneForTurn(EADTurnKind::Right, 0, 2), 0);

	// Out-of-range incoming lane clamps into the outgoing set.
	TestEqual("Clamp high", AADRoadGraph::MapLaneForTurn(EADTurnKind::Straight, 5, 2), 1);
	TestEqual("Clamp low", AADRoadGraph::MapLaneForTurn(EADTurnKind::Straight, -2, 2), 0);

	return true;
}

// Lane layout math on a two-way segment: counts per direction and the
// right-hand-traffic offset sign convention (lanes derived, no per-lane data).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADTrafficSegmentLaneMath,
	"ApexDrive.Traffic.RoadSegment Lane Math",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADTrafficSegmentLaneMath::RunTest(const FString& Parameters)
{
	AADRoadSegment* Segment = NewObject<AADRoadSegment>(GetTransientPackage());
	TestNotNull("Segment created", Segment);
	if (!Segment)
	{
		return false;
	}

	Segment->LanesPerDirection = 2;
	Segment->bTwoWay = true;
	Segment->LaneWidthCM = 350.0f;

	TestEqual("Two-way: 2 lanes along", Segment->GetLaneCount(true), 2);
	TestEqual("Two-way: 2 lanes against", Segment->GetLaneCount(false), 2);

	// Along-spline lanes sit on the spline's right (positive offsets), lane 0
	// nearest the center line; against-spline mirrors negative.
	TestEqual("Along lane 0 center at +175", Segment->GetLaneCenterOffset(true, 0), 175.0f);
	TestEqual("Along lane 1 center at +525", Segment->GetLaneCenterOffset(true, 1), 525.0f);
	TestEqual("Against lane 0 center at -175", Segment->GetLaneCenterOffset(false, 0), -175.0f);
	TestEqual("Against lane 1 center at -525", Segment->GetLaneCenterOffset(false, 1), -525.0f);

	// One-way road: no lanes against the spline direction.
	Segment->bTwoWay = false;
	TestEqual("One-way: 2 lanes along", Segment->GetLaneCount(true), 2);
	TestEqual("One-way: 0 lanes against", Segment->GetLaneCount(false), 0);

	return true;
}

// Segment speed limit resolution: lane override wins, 0 inherits the segment.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADTrafficSegmentSpeedLimit,
	"ApexDrive.Traffic.RoadSegment Speed Limit Resolution",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADTrafficSegmentSpeedLimit::RunTest(const FString& Parameters)
{
	AADRoadSegment* Segment = NewObject<AADRoadSegment>(GetTransientPackage());
	if (!Segment)
	{
		return false;
	}
	Segment->SpeedLimitKMH = 50.0f;

	FADLane InheritedLane;
	InheritedLane.SpeedLimitKMH = 0.0f;
	TestTrue("50 km/h -> 1388.9 cm/s",
		FMath::IsNearlyEqual(Segment->GetLaneSpeedLimitCMs(InheritedLane), 50.0f * 100000.0f / 3600.0f, 0.1f));

	FADLane OverrideLane;
	OverrideLane.SpeedLimitKMH = 30.0f;
	TestTrue("Lane override 30 km/h wins",
		FMath::IsNearlyEqual(Segment->GetLaneSpeedLimitCMs(OverrideLane), 30.0f * 100000.0f / 3600.0f, 0.1f));

	return true;
}

// FADTrafficCommand clamping keeps controller output inside valid ranges.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADTrafficCommandClamp,
	"ApexDrive.Traffic.Command Clamp To Valid Range",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADTrafficCommandClamp::RunTest(const FString& Parameters)
{
	FADTrafficCommand Command;
	Command.Throttle = 1.7f;
	Command.Brake = -0.5f;
	Command.Steering = 3.0f;
	Command.ClampToValidRange();

	TestEqual("Throttle clamped", Command.Throttle, 1.0f);
	TestEqual("Brake clamped", Command.Brake, 0.0f);
	TestEqual("Steering clamped", Command.Steering, 1.0f);

	Command.Steering = -2.0f;
	Command.ClampToValidRange();
	TestEqual("Steering clamped low", Command.Steering, -1.0f);

	return true;
}

// Stable-id value semantics: 0 invalid, Reset clears, equality by value.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADTrafficStableIds,
	"ApexDrive.Traffic.Types Stable Id Semantics",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADTrafficStableIds::RunTest(const FString& Parameters)
{
	FADRoadSegmentId A;
	TestFalse("Default id invalid", A.IsValid());

	A.Id = 7;
	TestTrue("Nonzero id valid", A.IsValid());

	FADRoadSegmentId B;
	B.Id = 7;
	TestTrue("Equality by value", A == B);

	B.Reset();
	TestFalse("Reset invalidates", B.IsValid());
	TestTrue("Reset changes equality", (A == B) == false);

	FADRoadNodeId NodeId;
	NodeId.Id = 3;
	FADRoadNodeId NodeIdCopy = NodeId;
	TestTrue("Node id copy equality", NodeId == NodeIdCopy);

	return true;
}

// Route step validity contract used by the controller progression.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADTrafficRouteStepValidity,
	"ApexDrive.Traffic.Types Route Step Validity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADTrafficRouteStepValidity::RunTest(const FString& Parameters)
{
	FADRouteStep Step;
	TestFalse("Default step invalid", Step.IsValid());

	Step.SegmentId.Id = 1;
	Step.bAlongSpline = true;
	Step.LaneIndex = 0;
	TestTrue("Assigned step valid", Step.IsValid());

	return true;
}

// Config asset defaults: density targets sane and ordered, cap respected.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FADTrafficConfigDefaults,
	"ApexDrive.Traffic.Config Defaults Sanity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FADTrafficConfigDefaults::RunTest(const FString& Parameters)
{
	const UADTrafficConfigDataAsset* Config = GetDefault<UADTrafficConfigDataAsset>();
	TestNotNull("Config CDO exists", Config);
	if (!Config)
	{
		return false;
	}

	TestTrue("Low <= Medium", Config->TargetVehiclesLow <= Config->TargetVehiclesMedium);
	TestTrue("Medium <= High", Config->TargetVehiclesMedium <= Config->TargetVehiclesHigh);
	TestTrue("Hard cap >= High target", Config->MaxVehiclesHardCap >= Config->TargetVehiclesHigh);
	TestTrue("Spawn interval > 0", Config->ManagerUpdateIntervalSeconds > 0.0f);
	TestTrue("Light timings positive", Config->GreenSeconds > 0.0f && Config->YellowSeconds > 0.0f && Config->RedSeconds > 0.0f);
	TestTrue("Comfortable deceleration positive", Config->ComfortableDecelerationCMs2 > 0.0f);
	TestTrue("Following headway positive", Config->FollowingHeadwaySeconds > 0.0f);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
