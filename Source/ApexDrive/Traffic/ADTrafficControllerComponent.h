// ADTrafficControllerComponent.h - Per-vehicle traffic driving brain.
// Location: Source/ApexDrive/Traffic/ADTrafficControllerComponent.h
//
// Attached to traffic vehicles by AADTrafficManager at spawn time (traffic
// pawns are ordinary AADVehicle children; the manager attaches + configures
// this component). Decides WHERE to go and HOW FAST; actuation happens
// through the Core-owned IADTrafficControllable interface - never through
// player input (Step 6 §12).
//
// Navigation model: follow the assigned (segment, direction, lane); aim a
// pure-pursuit look-ahead point on the lane; at the segment end pick the
// next step from the route (or wander randomly). Speed: lane limit x factor,
// constrained by the vehicle ahead (time-gap rule) and traffic lights
// (comfortable-deceleration stop planning). Stuck vehicles self-recover by
// snapping back onto the lane after StuckTimeSeconds.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ADTrafficTypes.h"
#include "ADRoadGraph.h" // FADRouteStep
#include "ADTrafficControllerComponent.generated.h"

class AADRoadSegment;
class AADTrafficManager;
class IADTrafficControllable;
struct FADLane;
struct FADTrafficCommand;

UCLASS(ClassGroup = (ApexDrive), meta = (BlueprintSpawnableComponent))
class UADTrafficControllerComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UADTrafficControllerComponent();

	//~ UActorComponent interface
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Manager wiring: config + agent-view source. Called once after spawn. */
	void Configure(AADTrafficManager* InManager, const UADTrafficConfigDataAsset* InConfig);

	/** Assigns the lane to follow; seeds per-vehicle jitter/rng. */
	void AssignLane(AADRoadSegment* Segment, bool bAlongSpline, int32 LaneIndex, float LaneJitterMaxCM, int32 Seed);

	/** Drops the assignment (despawn prep). */
	void ClearAssignment();

	bool HasAssignment() const { return CurrentSegment.IsValid(); }

	/** Manager-side performance knob: run decisions every Nth tick (1 = every tick). */
	void SetUpdateThinning(int32 Divisor);

	/**
	 * Route mode: drive toward a destination segment. Falls back to wander
	 * (documented in TrafficSystem.md) when no route exists within budget.
	 */
	void SetDestination(const FADRoadSegmentId& GoalSegment, bool bGoalAlong, int32 MaxSteps = 12);

	/** Debug/telemetry snapshot (fresh values each call). */
	FADTrafficVehicleTelemetry GetTelemetry() const;

	//~ Inspection (debug views) ------------------------------------------------
	AADRoadSegment* GetCurrentSegment() const { return CurrentSegment.Get(); }
	bool IsAlongSpline() const { return bAlongSpline; }
	int32 GetCurrentLaneIndex() const { return CurrentLaneIndex; }

private:
	//~ Update stages (one per tick, in order) ------------------------------------
	/** Projects the vehicle onto the lane; advances segment at the end. */
	void UpdateLaneProgression();

	/** Computes the unconstrained cruise speed for the current lane (cm/s). */
	float ComputeCruiseSpeedCMs() const;

	/** Following model: clamps DesiredSpeed by the vehicle ahead (cm/s). */
	void ApplyFollowingConstraint();

	/** Light model: computes the stop distance; clamps DesiredSpeed. */
	void ApplyTrafficLightConstraint();

	/** Pure-pursuit steering toward the lane aim point. */
	void ComputeSteering();

	/** Turns speed targets into throttle/brake/handbrake + hands to the owner. */
	void IssueCommand(float DeltaSeconds);

	/** Stuck detection + lane-snap recovery. */
	void UpdateStuckDetection(float DeltaSeconds);

	//~ Helpers ---------------------------------------------------------------------
	/** Interface to the owning vehicle (null when owner does not implement it). */
	IADTrafficControllable* GetControllable() const;

	/** True when a light ahead requires stopping; outputs the stop gap in cm. */
	bool ComputeLightStopDistance(float& OutStopGapCM) const;

	/** Nearest vehicle ahead on this lane (manager agent views); -1 when none. */
	float FindVehicleAheadCM(TWeakObjectPtr<AActor>& OutAhead) const;

	/** Lane-space helpers. */
	bool GetCurrentLane(FADLane& OutLane) const;

	//~ Wiring -----------------------------------------------------------------------
	TWeakObjectPtr<AADTrafficManager> Manager = nullptr;
	UPROPERTY()
	TObjectPtr<const UADTrafficConfigDataAsset> Config = nullptr;

	//~ Lane state ---------------------------------------------------------------------
	TWeakObjectPtr<AADRoadSegment> CurrentSegment = nullptr;
	bool bAlongSpline = true;
	int32 CurrentLaneIndex = 0;

	/** Per-vehicle lateral offset (jitter, seeded at spawn) in cm. */
	float LaneJitterOffsetCM = 0.0f;

	/** Cached spline distance of the vehicle (cm from spline start). */
	float CurrentS = 0.0f;

	//~ Route state ------------------------------------------------------------------------
	TArray<FADRouteStep> Route;
	int32 RouteIndex = 0;
	FRandomStream Rng;

	/** True when the lane ends with no valid continuation (hold + warn). */
	bool bDeadEnd = false;

	//~ Performance state --------------------------------------------------------------------
	int32 UpdateThinningDivisor = 1;
	int32 UpdateTickCounter = 0;

	//~ Speed state -----------------------------------------------------------------------
	float DesiredSpeedCMs = 0.0f;

	//~ Following state ---------------------------------------------------------------------
	TWeakObjectPtr<AActor> VehicleAhead = nullptr;
	float DistanceAheadCM = -1.0f;

	//~ Light state ---------------------------------------------------------------------------
	float LightStopGapCM = -1.0f;

	//~ Command state ---------------------------------------------------------------------------
	float CommandedSteering = 0.0f;
	bool bLastCommandWasBrake = false;

	//~ Stuck state ------------------------------------------------------------------------------
	float StuckTimerSeconds = 0.0f;
	float LastRecoveryTimeSeconds = -1000.0f;
};
