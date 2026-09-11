// ADTrafficControllerComponent.cpp - Implementation of UADTrafficControllerComponent.
// Location: Source/ApexDrive/Traffic/ADTrafficControllerComponent.cpp
#include "Traffic/ADTrafficControllerComponent.h"

#include "Traffic/ADRoadGraph.h"
#include "Traffic/ADRoadSegment.h"
#include "Traffic/ADRoadNode.h"
#include "Traffic/ADTrafficManager.h"
#include "Traffic/ADTrafficConfigDataAsset.h"
#include "Traffic/AADTrafficIntersection.h"
#include "Core/ADTrafficControllable.h"
#include "ApexDrive.h" // LogADTraffic
#include "GameFramework/Actor.h"
#include "Engine/World.h"

namespace
{
	constexpr float KMH_TO_CMS = 100000.0f / 3600.0f;

	/** Speed (cm/s) under which a vehicle counts as stopped. */
	constexpr float STOPPED_SPEED_CMS = 30.0f;

	/** How close to the segment end the lane transition happens (cm). */
	constexpr float TRANSITION_WINDOW_CM = 150.0f;

	/** Half-width fraction of the lane when testing whether an agent is on my lane. */
	constexpr float LANE_MATCH_FRACTION = 0.6f;

	/** Steering dead zone: below this yaw error the wheels hold centered. */
	constexpr float STEERING_DEADZONE_DEG = 2.0f;
}

UADTrafficControllerComponent::UADTrafficControllerComponent()
{
	// The manager gates distant vehicles via SetUpdateThinning; the component
	// itself just needs to be tickable.
	PrimaryComponentTick.bCanEverTick = true;
}

IADTrafficControllable* UADTrafficControllerComponent::GetControllable() const
{
	return Cast<IADTrafficControllable>(GetOwner());
}

void UADTrafficControllerComponent::Configure(AADTrafficManager* InManager, const UADTrafficConfigDataAsset* InConfig)
{
	Manager = InManager;
	Config = InConfig;
}

void UADTrafficControllerComponent::SetUpdateThinning(int32 Divisor)
{
	UpdateThinningDivisor = FMath::Max(Divisor, 1);
}

void UADTrafficControllerComponent::AssignLane(AADRoadSegment* Segment, bool bInAlongSpline, int32 LaneIndex, float LaneJitterMaxCM, int32 Seed)
{
	CurrentSegment = Segment;
	bAlongSpline = bInAlongSpline;
	CurrentLaneIndex = FMath::Max(LaneIndex, 0);
	Rng = FRandomStream(Seed);
	LaneJitterOffsetCM = (LaneJitterMaxCM > 0.0f)
		? static_cast<float>(Rng.RandRange(-static_cast<int32>(LaneJitterMaxCM), static_cast<int32>(LaneJitterMaxCM)))
		: 0.0f;

	// Project the freshly spawned vehicle onto the lane.
	if (const AADRoadSegment* SegmentActor = CurrentSegment.Get())
	{
		float Lateral = 0.0f;
		SegmentActor->ProjectPointToSpline(GetOwner()->GetActorLocation(), CurrentS, Lateral);
	}

	Route.Reset();
	RouteIndex = 0;
	bDeadEnd = false;
	StuckTimerSeconds = 0.0f;

	UE_LOG(LogADTraffic, Log, TEXT("Traffic %s assigned: seg %d dir %s lane %d (jitter %.0f cm)."),
		*GetOwner()->GetName(), CurrentSegment->SegmentId.Id, bAlongSpline ? TEXT("fwd") : TEXT("rev"),
		CurrentLaneIndex, LaneJitterOffsetCM);
}

void UADTrafficControllerComponent::ClearAssignment()
{
	CurrentSegment = nullptr;
	Route.Reset();
	RouteIndex = 0;
	bDeadEnd = false;
}

void UADTrafficControllerComponent::SetDestination(const FADRoadSegmentId& GoalSegment, bool bGoalAlong, int32 MaxSteps)
{
	Route.Reset();
	RouteIndex = 0;

	AADRoadGraph* Graph = AADRoadGraph::Get(GetWorld());
	if (!Graph || !CurrentSegment.IsValid())
	{
		return; // wander mode
	}

	if (Graph->FindRoute(CurrentSegment->SegmentId, bAlongSpline, GoalSegment, bGoalAlong, MaxSteps, Route))
	{
		RouteIndex = 0;
		UE_LOG(LogADTraffic, Log, TEXT("Traffic %s route: %d steps to seg %d."),
			*GetOwner()->GetName(), Route.Num(), GoalSegment.Id);
	}
	else
	{
		// No route within budget: fall back to wander (documented behavior).
		UE_LOG(LogADTraffic, Verbose, TEXT("Traffic %s: no route to seg %d within %d steps; wandering."),
			*GetOwner()->GetName(), GoalSegment.Id, MaxSteps);
	}
}

bool UADTrafficControllerComponent::GetCurrentLane(FADLane& OutLane) const
{
	const AADRoadSegment* Segment = CurrentSegment.Get();
	return Segment && Segment->GetLane(bAlongSpline, CurrentLaneIndex, OutLane);
}

float UADTrafficControllerComponent::ComputeCruiseSpeedCMs() const
{
	FADLane Lane;
	if (!GetCurrentLane(Lane) || !Config)
	{
		return 0.0f;
	}

	const AADRoadSegment* Segment = CurrentSegment.Get();
	const float Limit = Segment->GetLaneSpeedLimitCMs(Lane);
	float Cruise = Limit * Config->TargetSpeedFactor;
	if (Config->TargetSpeedMaxKMH > 0.0f)
	{
		Cruise = FMath::Min(Cruise, Config->TargetSpeedMaxKMH * KMH_TO_CMS);
	}
	return Cruise;
}

void UADTrafficControllerComponent::UpdateLaneProgression()
{
	AADRoadSegment* Segment = CurrentSegment.Get();
	if (!Segment)
	{
		return;
	}

	// Refresh the projection (vehicle moved).
	float Lateral = 0.0f;
	Segment->ProjectPointToSpline(GetOwner()->GetActorLocation(), CurrentS, Lateral);

	const float Length = Segment->GetSplineLengthCM();
	const float DistanceToEnd = bAlongSpline ? (Length - CurrentS) : CurrentS;

	if (DistanceToEnd > TRANSITION_WINDOW_CM)
	{
		return;
	}

	// --- Lane transition -------------------------------------------------------
	FADRouteStep Next;
	bool bHasNext = false;

	if (Route.IsValidIndex(RouteIndex) && Route[RouteIndex].SegmentId == CurrentSegment->SegmentId)
	{
		if (Route.IsValidIndex(RouteIndex + 1))
		{
			Next = Route[RouteIndex + 1];
			++RouteIndex;
			bHasNext = true;
		}
		else
		{
			// Destination reached: continue wandering from here.
			Route.Reset();
			RouteIndex = 0;
		}
	}

	if (!bHasNext)
	{
		AADRoadGraph* Graph = AADRoadGraph::Get(GetWorld());
		if (Graph)
		{
			bHasNext = Graph->PickRandomNext(CurrentSegment->SegmentId, bAlongSpline, Rng, Next);
		}
	}

	if (!bHasNext)
	{
		// Dead end: hold position here (brake + handbrake). Warn once.
		if (!bDeadEnd)
		{
			bDeadEnd = true;
			UE_LOG(LogADTraffic, Warning, TEXT("Traffic %s: dead end at seg %d; holding."),
				*GetOwner()->GetName(), CurrentSegment->SegmentId.Id);
		}
		return;
	}

	// --- Execute the transition -----------------------------------------------------
	AADRoadGraph* Graph = AADRoadGraph::Get(GetWorld());
	AADRoadSegment* NextSegment = Graph ? Graph->FindSegment(Next.SegmentId) : nullptr;
	if (!NextSegment)
	{
		return;
	}

	// Incoming lane direction at the segment end (my current travel).
	FADLane CurrentLane;
	const float TailS = bAlongSpline ? Length : 0.0f;
	const FVector IncomingDir = GetCurrentLane(CurrentLane)
		? Segment->GetLaneDirection(CurrentLane, TailS)
		: GetOwner()->GetActorForwardVector();

	// Outgoing lane direction at the next segment's entry.
	FADLane NextLane;
	NextSegment->GetLane(Next.bAlongSpline, Next.LaneIndex, NextLane);
	const float HeadS = Next.bAlongSpline ? 0.0f : NextSegment->GetSplineLengthCM();
	const FVector OutgoingDir = NextSegment->GetLaneDirection(NextLane, HeadS);

	// Choose the outgoing lane with the turn mapping (deterministic).
	const EADTurnKind Turn = AADRoadGraph::ClassifyTurn(IncomingDir, OutgoingDir);
	const int32 OutLaneCount = NextSegment->GetLaneCount(Next.bAlongSpline);
	const int32 OutLaneIndex = AADRoadGraph::MapLaneForTurn(Turn, CurrentLaneIndex, OutLaneCount);

	// Rebuild the lane transform for the reset placement.
	FADLane OutLane;
	NextSegment->GetLane(Next.bAlongSpline, OutLaneIndex, OutLane);

	// Vehicle teleports to the next lane's entry transform (Step 6 model:
	// lane continuity via reset, not full free-form intersection driving).
	IADTrafficControllable* Controllable = GetControllable();
	if (Controllable)
	{
		Controllable->TrafficResetToLane(NextSegment->GetLaneTransform(OutLane, HeadS));
	}

	CurrentSegment = NextSegment;
	bAlongSpline = Next.bAlongSpline;
	CurrentLaneIndex = OutLaneIndex;
	CurrentS = HeadS;
	bDeadEnd = false;
}

float UADTrafficControllerComponent::FindVehicleAheadCM(TWeakObjectPtr<AActor>& OutAhead) const
{
	OutAhead = nullptr;
	DistanceAheadCM = -1.0f;

	AADTrafficManager* ManagerPtr = Manager.Get();
	if (!ManagerPtr || !Config)
	{
		return -1.0f;
	}

	const AActor* Self = GetOwner();
	const FVector MyLocation = Self->GetActorLocation();
	const FVector MyForward = Self->GetActorForwardVector().GetSafeNormal2D();
	if (MyForward.IsNearlyZero())
	{
		return -1.0f;
	}
	const FVector MyRight = FVector::CrossProduct(FVector::UpVector, MyForward).GetSafeNormal2D();

	IADTrafficControllable* SelfControllable = GetControllable();
	const float MyRadius = SelfControllable ? SelfControllable->TrafficGetBoundingRadiusCM() : 200.0f;

	const float LaneHalfWidth = (CurrentSegment.IsValid()
		? CurrentSegment.Get()->LaneWidthCM * LANE_MATCH_FRACTION
		: 200.0f);

	float BestForwardCM = FLT_MAX;
	for (const FADTrafficAgentView& Agent : ManagerPtr->GetAgentViews())
	{
		AActor* Actor = Agent.Actor.Get();
		if (!Actor || Actor == Self)
		{
			continue;
		}

		const FVector Delta = Actor->GetActorLocation() - MyLocation;
		const float ForwardCM = FVector::DotProduct(Delta, MyForward);
		if (ForwardCM <= 0.0f || ForwardCM > Config->DetectionRadiusCM)
		{
			continue; // behind or too far
		}

		// Same travel direction only: oncoming traffic is excluded via heading.
		const FVector OtherForward = Actor->GetActorForwardVector().GetSafeNormal2D();
		if (Agent.bStatic == false && FVector::DotProduct(OtherForward, MyForward) < 0.7f)
		{
			continue;
		}

		// Lateral gate: roughly in my corridor (lane-following vehicles are).
		const float LateralCM = FMath::Abs(FVector::DotProduct(Delta, MyRight));
		const float LateralLimit = FMath::Max(LaneHalfWidth, MyRadius * 0.8f);
		if (LateralCM > LateralLimit)
		{
			continue;
		}

		// Bumper gap: center distance minus both bounding radii.
		float Gap = ForwardCM - MyRadius;
		if (const IADTrafficControllable* Other = Cast<IADTrafficControllable>(Actor))
		{
			Gap -= Other->TrafficGetBoundingRadiusCM();
		}

		if (Gap < BestForwardCM)
		{
			BestForwardCM = Gap;
			OutAhead = Actor;
		}
	}

	return (OutAhead.IsValid()) ? BestForwardCM : -1.0f;
}

void UADTrafficControllerComponent::ApplyFollowingConstraint()
{
	TWeakObjectPtr<AActor> Ahead;
	const float Gap = FindVehicleAheadCM(Ahead);
	VehicleAhead = Ahead;
	DistanceAheadCM = Gap;

	if (!Ahead.IsValid() || !Config)
	{
		return;
	}

	// Time-gap rule: desired distance = min gap + own speed * headway.
	const float MySpeed = GetControllable() ? GetControllable()->TrafficGetForwardSpeedCMs() : 0.0f;
	const float DesiredDistance = Config->MinFollowingGapCM + MySpeed * Config->FollowingHeadwaySeconds;

	if (Gap < DesiredDistance)
	{
		// Leader-relative target: match the leader's speed, minus a slowdown
		// proportional to the gap deficit (headway acts as the timescale).
		const IADTrafficControllable* Other = Cast<IADTrafficControllable>(Ahead.Get());
		const float LeaderSpeed = Other ? FMath::Max(Other->TrafficGetForwardSpeedCMs(), 0.0f) : 0.0f;
		const float Excess = DesiredDistance - Gap;
		const float Slowdown = Excess / FMath::Max(Config->FollowingHeadwaySeconds, 0.1f);
		DesiredSpeedCMs = FMath::Min(DesiredSpeedCMs, FMath::Max(LeaderSpeed - Slowdown, 0.0f));
	}
}

void UADTrafficControllerComponent::ApplyTrafficLightConstraint()
{
	LightStopGapCM = -1.0f;

	if (!Config || Config->bEnableTrafficLights == false)
	{
		return;
	}

	if (ComputeLightStopDistance(LightStopGapCM) == false)
	{
		return; // no light constraint this tick
	}

	// Max speed that still stops comfortably before the stop line:
	// v = sqrt(2 * a * d) with d = gap - stop-line offset.
	const float StoppingRoom = FMath::Max(LightStopGapCM - Config->StopLineGapCM, 0.0f);
	const float StopApproachSpeed = FMath::Sqrt(2.0f * Config->ComfortableDecelerationCMs2 * StoppingRoom);
	DesiredSpeedCMs = FMath::Min(DesiredSpeedCMs, StopApproachSpeed);
}

bool UADTrafficControllerComponent::ComputeLightStopDistance(float& OutStopGapCM) const
{
	OutStopGapCM = -1.0f;

	AADRoadSegment* Segment = CurrentSegment.Get();
	AADTrafficManager* ManagerPtr = Manager.Get();
	if (!Segment || !ManagerPtr || !Config)
	{
		return false;
	}

	const float Length = Segment->GetSplineLengthCM();
	const float DistanceToEnd = bAlongSpline ? (Length - CurrentS) : CurrentS;
	if (DistanceToEnd > Config->DetectionRadiusCM)
	{
		return false;
	}

	// The exit node must be an intersection with a controlling group.
	AADRoadNode* ExitNode = bAlongSpline ? Segment->EndNode.Get() : Segment->StartNode.Get();
	if (!ExitNode || ExitNode->bIsIntersection == false)
	{
		return false;
	}

	AADTrafficIntersection* Intersection = AADTrafficIntersection::GetIntersectionForNode(GetWorld(), ExitNode);
	if (!Intersection)
	{
		return false;
	}

	const EADTrafficLightState State = Intersection->GetStateForNode(ExitNode);
	if (State == EADTrafficLightState::Green)
	{
		return false; // proceed
	}

	if (State == EADTrafficLightState::Yellow)
	{
		// Proceed when we cannot stop comfortably in the remaining yellow.
		const float Speed = GetControllable() ? GetControllable()->TrafficGetSpeedCMs() : 0.0f;
		const float BrakingSeconds = Speed / Config->ComfortableDecelerationCMs2;
		if (BrakingSeconds > Intersection->GetSecondsUntilNextChange() ||
			BrakingSeconds > Config->YellowProceedSeconds)
		{
			return false;
		}
	}

	OutStopGapCM = DistanceToEnd;
	return true;
}

void UADTrafficControllerComponent::ComputeSteering()
{
	CommandedSteering = 0.0f;

	FADLane Lane;
	if (!GetCurrentLane(Lane) || !Config)
	{
		return;
	}

	const AADRoadSegment* Segment = CurrentSegment.Get();
	const AActor* Self = GetOwner();

	// Pure-pursuit aim point on the lane (+ the seeded per-vehicle jitter,
	// applied along the actor's right axis as a lane-relative approximation).
	const float AimS = FMath::Clamp(CurrentS + Config->LookAheadCM, 0.0f, Segment->GetSplineLengthCM());
	const FVector AimPoint = Segment->GetLanePosition(Lane, AimS)
		+ Self->GetActorRightVector() * LaneJitterOffsetCM;

	// Yaw error between the vehicle forward and the aim direction.
	const FVector ToAim = AimPoint - Self->GetActorLocation();
	if (ToAim.SizeSquared2D() < KINDA_SMALL_NUMBER)
	{
		return;
	}

	const float YawSelf = Self->GetActorForwardVector().Rotation().Yaw;
	const float YawAim = ToAim.GetSafeNormal2D().Rotation().Yaw;
	float YawError = YawAim - YawSelf;
	// Normalize to [-180, 180] (verified API only; no engine wrap helper).
	YawError = FMath::Fmod(YawError + 180.0f, 360.0f);
	if (YawError < 0.0f)
	{
		YawError += 360.0f;
	}
	YawError -= 180.0f;

	if (FMath::Abs(YawError) < STEERING_DEADZONE_DEG)
	{
		return; // wheels hold center
	}

	// P-controller with a gain clamp (the pawn's handling smooths further).
	CommandedSteering = FMath::Clamp(YawError / 90.0f * Config->SteeringGain, -1.0f, 1.0f);
}

void UADTrafficControllerComponent::IssueCommand(float DeltaSeconds)
{
	IADTrafficControllable* Controllable = GetControllable();
	if (!Controllable || !Config)
	{
		return;
	}

	FADTrafficCommand Command;
	const float CurrentSpeed = Controllable->TrafficGetForwardSpeedCMs();

	if (bDeadEnd)
	{
		// Hold position at a dead end.
		Command.Brake = 1.0f;
		Command.bHandbrake = true;
	}
	else if (CurrentSpeed < DesiredSpeedCMs - STOPPED_SPEED_CMS)
	{
		// Accelerate toward the desired speed.
		Command.Throttle = Config->ThrottleAmount;
	}
	else if (CurrentSpeed > DesiredSpeedCMs + STOPPED_SPEED_CMS)
	{
		// Brake toward the desired speed.
		Command.Brake = Config->BrakeAmount;
		bLastCommandWasBrake = true;
	}
	else
	{
		// Cruise: tiny throttle to counteract drag.
		Command.Throttle = Config->ThrottleAmount * 0.3f;
	}

	// Standstill handling: handbrake when stopped and wanting to stay stopped.
	const bool bWantStop = (DesiredSpeedCMs < STOPPED_SPEED_CMS * 0.5f) ||
		(DistanceAheadCM >= 0.0f && DistanceAheadCM <= Config->MinFollowingGapCM);
	if (bWantStop && CurrentSpeed < STOPPED_SPEED_CMS)
	{
		// Handbrake holds the vehicle without arming the reverse state machine
		// (brake input at standstill would flip it into reverse gear).
		Command.Throttle = 0.0f;
		Command.Brake = 0.0f;
		Command.bHandbrake = true;
	}

	Command.Steering = CommandedSteering;
	Command.ClampToValidRange();
	bLastCommandWasBrake = Command.Brake > KINDA_SMALL_NUMBER;
	Controllable->TrafficApplyCommand(Command);
}

void UADTrafficControllerComponent::UpdateStuckDetection(float DeltaSeconds)
{
	IADTrafficControllable* Controllable = GetControllable();
	if (!Controllable || !Config)
	{
		return;
	}

	const float Speed = Controllable->TrafficGetSpeedCMs();
	const bool bWantsToMove = bDeadEnd == false && DesiredSpeedCMs > STOPPED_SPEED_CMS;
	const bool bStopped = Speed < Config->StuckSpeedThresholdCMs;

	if (bWantsToMove && bStopped)
	{
		StuckTimerSeconds += DeltaSeconds;
	}
	else
	{
		StuckTimerSeconds = 0.0f;
	}

	if (StuckTimerSeconds >= Config->StuckTimeSeconds)
	{
		const UWorld* World = GetWorld();
		const float Now = World ? World->GetTimeSeconds() : 0.0f;
		if (Now - LastRecoveryTimeSeconds >= Config->RecoveryCooldownSeconds)
		{
			// Recover: snap back onto the lane entry of the current lane.
			FADLane Lane;
			AADRoadSegment* Segment = CurrentSegment.Get();
			if (Segment && GetCurrentLane(Lane))
			{
				const float EntryS = bAlongSpline ? 0.0f : Segment->GetSplineLengthCM();
				Controllable->TrafficResetToLane(Segment->GetLaneTransform(Lane, EntryS));
				LastRecoveryTimeSeconds = Now;
				StuckTimerSeconds = 0.0f;
				if (AADTrafficManager* ManagerPtr = Manager.Get())
				{
					ManagerPtr->AddRecovery();
				}
				UE_LOG(LogADTraffic, Log, TEXT("Traffic %s recovered (stuck %.1f s)."),
					*GetOwner()->GetName(), Config->StuckTimeSeconds);
			}
		}
	}
}

void UADTrafficControllerComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// Thinning: distant vehicles run decisions every Nth tick.
	++UpdateTickCounter;
	if ((UpdateTickCounter % UpdateThinningDivisor) != 0)
	{
		return;
	}

	IADTrafficControllable* Controllable = GetControllable();
	if (!Controllable || !Config || !HasAssignment())
	{
		return;
	}

	UpdateLaneProgression();

	DesiredSpeedCMs = ComputeCruiseSpeedCMs();
	ApplyFollowingConstraint();
	ApplyTrafficLightConstraint();
	ComputeSteering();
	IssueCommand(DeltaTime);
	UpdateStuckDetection(DeltaTime);
}

FADTrafficVehicleTelemetry UADTrafficControllerComponent::GetTelemetry() const
{
	FADTrafficVehicleTelemetry T;
	T.CurrentSegment = CurrentSegment.Get();
	T.CurrentLaneIndex = CurrentLaneIndex;
	T.CurrentSpeedKMH = (GetControllable() ? GetControllable()->TrafficGetSpeedCMs() : 0.0f) / KMH_TO_CMS;
	T.TargetSpeedKMH = DesiredSpeedCMs / KMH_TO_CMS;
	T.DistanceToVehicleAheadCM = DistanceAheadCM;
	T.NextLightState = (LightStopGapCM >= 0.0f) ? EADTrafficLightState::Red : EADTrafficLightState::Green;
	T.RouteSegmentsRemaining = FMath::Max(Route.Num() - RouteIndex, 0);
	T.bBraking = bLastCommandWasBrake;
	T.bStopped = GetControllable() ? (GetControllable()->TrafficGetSpeedCMs() < STOPPED_SPEED_CMS) : false;

	// State classification (coarse, for debug/HUD).
	if (!HasAssignment())
	{
		T.State = EADTrafficVehicleState::Unassigned;
	}
	else if (bDeadEnd)
	{
		T.State = EADTrafficVehicleState::Stuck;
	}
	else if (LightStopGapCM >= 0.0f && T.bStopped)
	{
		T.State = EADTrafficVehicleState::StoppedAtLight;
	}
	else if (LightStopGapCM >= 0.0f)
	{
		T.State = EADTrafficVehicleState::ApproachingRed;
	}
	else if (Config && DistanceAheadCM >= 0.0f && DistanceAheadCM < Config->DetectionRadiusCM * 0.5f)
	{
		T.State = EADTrafficVehicleState::FollowingVehicle;
	}
	else
	{
		T.State = EADTrafficVehicleState::FollowingLane;
	}

	return T;
}
