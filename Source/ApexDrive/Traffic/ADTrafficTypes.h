// ADTrafficTypes.h - Shared traffic enums, struct types and delegates.
// Location: Source/ApexDrive/Traffic/ADTrafficTypes.h
//
// Value types shared across the traffic system. Pure data + tiny pure
// helpers; no engine calls, no behavior. Kept in one header like
// ADVehicleTypes.h (accepted exception to one-class-per-file).
#pragma once

#include "CoreMinimal.h"
#include "ADTrafficTypes.generated.h"

class AADRoadSegment;
class AActor;

/** Traffic light signal phase. */
UENUM(BlueprintType)
enum class EADTrafficLightState : uint8
{
	Red,
	Yellow,
	Green
};

/** High-level driving state of one traffic vehicle (telemetry + debug). */
UENUM(BlueprintType)
enum class EADTrafficVehicleState : uint8
{
	/** Spawned, not yet assigned a lane. */
	Unassigned,
	/** Following its lane normally. */
	FollowingLane,
	/** Decelerating because a yellow light requires a stop. */
	ApproachingRed,
	/** Holding before a red light (or a blocked intersection). */
	StoppedAtLight,
	/** Slowing/holding because of the vehicle ahead. */
	FollowingVehicle,
	/** Execute a lane change / turn through an intersection. */
	Turning,
	/** Stuck (blocked too long); awaiting or performing recovery. */
	Stuck
};

/** Traffic density presets - the traffic manager maps these to concrete counts. */
UENUM(BlueprintType)
enum class EADTrafficDensity : uint8
{
	Low,
	Medium,
	High
};

/** Stable persistent identifier for a road node (save-system friendly; §30). */
USTRUCT(BlueprintType)
struct FADRoadNodeId
{
	GENERATED_BODY()

	/** 0 = invalid. Assigned by the road graph at registration time. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Traffic")
	int32 Id = 0;

	bool IsValid() const { return Id > 0; }
	void Reset() { Id = 0; }
	bool operator==(const FADRoadNodeId& Other) const { return Id == Other.Id; }
};

/** Stable persistent identifier for a road segment (save-system friendly). */
USTRUCT(BlueprintType)
struct FADRoadSegmentId
{
	GENERATED_BODY()

	/** 0 = invalid. Assigned by the road graph at registration time. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Traffic")
	int32 Id = 0;

	bool IsValid() const { return Id > 0; }
	void Reset() { Id = 0; }
	bool operator==(const FADRoadSegmentId& Other) const { return Id == Other.Id; }
};

/** Hash for the ids so they can key TMap/TSet. */
FORCEINLINE uint32 GetTypeHash(const FADRoadSegmentId& Seg) { return ::GetTypeHash(Seg.Id); }
FORCEINLINE uint32 GetTypeHash(const FADRoadNodeId& Node) { return ::GetTypeHash(Node.Id); }

/**
 * FADLane - one drivable lane of a road segment.
 *
 * Lanes are the unit traffic navigates. Direction is along the segment
 * spline: negative Offset = opposite direction of the spline tangent
 * (two-way roads store two directions), lane index counts from the road
 * center. A lane becomes valid only through the owning segment.
 */
USTRUCT(BlueprintType)
struct FADLane
{
	GENERATED_BODY()

	/** Unique-in-segment lane index (0 = innermost/rightmost of its direction). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic")
	int32 LaneIndex = 0;

	/** True when the lane runs along the spline direction; false = opposite. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic")
	bool bAlongSpline = true;

	/** Lateral offset from the spline in cm (positive = spline-right). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic")
	float LateralOffsetCM = 0.0f;

	/** Lane-specific speed limit in km/h; 0 = inherit the segment's limit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic")
	float SpeedLimitKMH = 0.0f;
};

/**
 * FADTurnConnection - one valid turn at an intersection: (from lane) ->
 * (to segment, to lane). Pure connectivity data; the intersection stores
 * the full table.
 */
USTRUCT(BlueprintType)
struct FADTurnConnection
{
	GENERATED_BODY()

	/** Incoming segment the turn leaves from. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic")
	TObjectPtr<AADRoadSegment> FromSegment = nullptr;

	/** Lane index on the incoming segment. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic")
	int32 FromLaneIndex = 0;

	/** Outgoing segment the turn leads to. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic")
	TObjectPtr<AADRoadSegment> ToSegment = nullptr;

	/** Lane index on the outgoing segment. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic")
	int32 ToLaneIndex = 0;
};

/** Fired when a traffic light group switches phase. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FADTrafficLightChanged, EADTrafficLightState, NewState, float, SecondsUntilNextChange);

/**
 * FADTrafficAgentView - one other vehicle as the controller sees it.
 * Built by AADTrafficManager from its registered agents; consumption is
 * through the Core interface contract, never through concrete pawn types.
 */
USTRUCT(BlueprintType)
struct FADTrafficAgentView
{
	GENERATED_BODY()

	/** Owning actor (vehicle pawn). */
	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Traffic")
	TWeakObjectPtr<AActor> Actor = nullptr;

	/** Signed forward speed in cm/s (negative when reversing). */
	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Traffic")
	float SpeedCMs = 0.0f;

	/** Frozen/stationary this frame (parked blocker or standstill hold). */
	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Traffic")
	bool bStatic = false;
};

/**
 * FADTrafficVehicleTelemetry - one-frame snapshot of one traffic vehicle.
 * Built by UADTrafficControllerComponent::GetTelemetry for debug views.
 */
USTRUCT(BlueprintType)
struct FADTrafficVehicleTelemetry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Traffic")
	EADTrafficVehicleState State = EADTrafficVehicleState::Unassigned;

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Traffic")
	TObjectPtr<AADRoadSegment> CurrentSegment = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Traffic")
	int32 CurrentLaneIndex = -1;

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Traffic")
	float CurrentSpeedKMH = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Traffic")
	float TargetSpeedKMH = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Traffic")
	float DistanceToVehicleAheadCM = -1.0f;

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Traffic")
	EADTrafficLightState NextLightState = EADTrafficLightState::Green;

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Traffic")
	bool bBraking = false;

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Traffic")
	bool bStopped = false;

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Traffic")
	int32 RouteSegmentsRemaining = 0;
};

/**
 * FADTrafficStats - manager-level counters (debug/telemetry).
 */
USTRUCT(BlueprintType)
struct FADTrafficStats
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Traffic")
	int32 ActiveVehicles = 0;

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Traffic")
	int32 MaxVehicles = 0;

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Traffic")
	int32 SpawnedTotal = 0;

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Traffic")
	int32 DespawnedTotal = 0;

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Traffic")
	int32 RecoveriesTotal = 0;
};
