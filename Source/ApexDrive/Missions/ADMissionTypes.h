// ADMissionTypes.h - Shared mission enums, structs and state-transition helpers.
// Location: Source/ApexDrive/Missions/ADMissionTypes.h
//
// Value types shared across the mission system. Pure data + tiny pure
// helpers; no engine calls, no behavior. Kept in one header like
// ADVehicleTypes.h / ADTrafficTypes.h (accepted exception to one-class-per-file).
//
// Layering: this header includes CoreMinimal only. It must never include
// Vehicles/, Traffic/ or Presentation/ headers (ProjectArchitecture 1/4).
#pragma once

#include "CoreMinimal.h"
#include "ADMissionTypes.generated.h"

/** Lifecycle state of one mission (manager-owned, save-compatible via MissionID). */
UENUM(BlueprintType)
enum class EADMissionState : uint8
{
	/** Prerequisites unmet; cannot start. */
	Locked,
	/** Prerequisites met; can start. */
	Available,
	/** Currently running. */
	Active,
	/** All required objectives completed. Terminal. */
	Completed,
	/** A failure condition fired. Terminal (restartable if the definition allows). */
	Failed,
	/** Player/system cancelled. Terminal (restartable if the definition allows). */
	Cancelled
};

/** Lifecycle state of one objective instance. */
UENUM(BlueprintType)
enum class EADMissionObjectiveState : uint8
{
	Inactive,
	Active,
	Completed,
	Failed
};

/** Reusable objective kinds supported by the Step 8 framework. */
UENUM(BlueprintType)
enum class EADMissionObjectiveType : uint8
{
	DriveToLocation,
	ReachSpeed,
	FollowVehicle,
	AvoidDamage,
	DeliverVehicle,
	StayInsideArea,
	WaitForTime,
	CollectVehicle
};

/** Prerequisite kinds. Only data; evaluation lives in AADMissionManager. */
UENUM(BlueprintType)
enum class EADMissionPrerequisiteType : uint8
{
	/** Another mission must be Completed (MissionID). */
	CompletedMission,
	/** At least Count missions must be Completed. */
	MinCompletedCount,
	/** A named flag must be registered true (extension point for
	 *  reputation / vehicle / district gates owned by future systems). */
	CustomFlag
};

/**
 * FADMissionPrerequisite - one gate on a mission definition.
 * Evaluated by AADMissionManager::EvaluateAvailability().
 */
USTRUCT(BlueprintType)
struct FADMissionPrerequisite
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Missions")
	EADMissionPrerequisiteType Type = EADMissionPrerequisiteType::CompletedMission;

	/** Used when Type == CompletedMission. Stable MissionID, never a raw reference. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Missions")
	FName MissionID = NAME_None;

	/** Used when Type == MinCompletedCount. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Missions", meta = (ClampMin = "0"))
	int32 Count = 0;

	/** Used when Type == CustomFlag. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Missions")
	FName CustomFlag = NAME_None;
};

/**
 * FADMissionReward - structured mission result for FUTURE systems.
 * Step 8 only produces this data; no economy/progression is implemented.
 */
USTRUCT(BlueprintType)
struct FADMissionReward
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Missions")
	int32 MoneyAmount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Missions")
	int32 ReputationAmount = 0;

	/** Stable unlock references (vehicle IDs, district IDs, ...). Consumed later. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Missions")
	TArray<FName> UnlockIDs;
};

/**
 * FADMissionObjectiveDef - data-driven definition of one objective.
 *
 * Per-type field usage (unused fields are ignored):
 * - DriveToLocation: TargetLocation (+TargetActorTag marker override), RadiusCM.
 * - ReachSpeed: TargetSpeedKMH, HoldTimeSeconds (0 = instant).
 * - FollowVehicle: TargetActorTag (target actor), RadiusCM (max distance),
 *   DurationSeconds (required time inside).
 * - AvoidDamage: MaxDamageAllowed (<= 0 = any damage fails). Constraint: never
 *   auto-completes; the mission completes around it.
 * - DeliverVehicle: TargetLocation (+tag override), RadiusCM, RequiredVehicleTag
 *   (player pawn must carry the tag; empty = any vehicle).
 * - StayInsideArea: TargetLocation (+tag override), RadiusCM. Constraint: fails
 *   the mission when the player leaves.
 * - WaitForTime: DurationSeconds; optional area gate via TargetLocation/RadiusCM
 *   (RadiusCM <= 0 = anywhere).
 * - CollectVehicle: TargetActorTag (vehicle to collect), RadiusCM (collect radius).
 *
 * Locations: prefer TargetActorTag pointing at an AADMissionLocationMarker;
 * TargetLocation is the test/blockout fallback. No world coordinates live in C++.
 */
USTRUCT(BlueprintType)
struct FADMissionObjectiveDef
{
	GENERATED_BODY()

	/** Stable per-mission objective id (unique within the mission). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Missions")
	FName ObjectiveID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Missions")
	EADMissionObjectiveType ObjectiveType = EADMissionObjectiveType::DriveToLocation;

	/** Designer-facing short instruction (future UI reads this). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Missions")
	FText Description;

	/** Fallback world location (cm). Prefer TargetActorTag markers in real levels. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Missions")
	FVector TargetLocation = FVector::ZeroVector;

	/** Location-marker tag or target-actor tag (see per-type usage above). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Missions")
	FName TargetActorTag = NAME_None;

	/** Generic radius in cm (arrival / area / collect / follow-max). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Missions", meta = (ClampMin = "0.0"))
	float RadiusCM = 500.0f;

	/** Target speed in km/h (ReachSpeed). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Missions", meta = (ClampMin = "0.0"))
	float TargetSpeedKMH = 0.0f;

	/** Generic duration in seconds (WaitForTime, FollowVehicle hold). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Missions", meta = (ClampMin = "0.0"))
	float DurationSeconds = 0.0f;

	/** Sustained time in seconds (ReachSpeed). 0 = instant. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Missions", meta = (ClampMin = "0.0"))
	float HoldTimeSeconds = 0.0f;

	/** Damage budget (AvoidDamage). <= 0 = any damage fails. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Missions", meta = (ClampMin = "0.0"))
	float MaxDamageAllowed = 0.0f;

	/** Required pawn tag (DeliverVehicle). Empty = any vehicle. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Missions")
	FName RequiredVehicleTag = NAME_None;
};

/** UI/debug-facing snapshot of the active mission (no logic, no refs). */
USTRUCT(BlueprintType)
struct FADMissionTelemetry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Missions")
	FName MissionID = NAME_None;

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Missions")
	EADMissionState MissionState = EADMissionState::Locked;

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Missions")
	FName ActiveObjectiveID = NAME_None;

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Missions")
	EADMissionObjectiveState ActiveObjectiveState = EADMissionObjectiveState::Inactive;

	/** 0..1 progress of the active objective. */
	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Missions")
	float ObjectiveProgress01 = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Missions")
	float ElapsedSeconds = 0.0f;

	/** Seconds left on the mission timer; -1 when the mission has no timer. */
	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Missions")
	float RemainingSeconds = -1.0f;

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Missions")
	FString FailureReason;

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Missions")
	int32 CompletedObjectiveCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Missions")
	int32 TotalObjectiveCount = 0;
};

/** Save-compatible per-mission record (stable IDs only, no object refs). */
USTRUCT(BlueprintType)
struct FADMissionSaveData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Missions")
	FName MissionID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Missions")
	EADMissionState State = EADMissionState::Locked;
};

/** True for terminal states (Completed/Failed/Cancelled). */
inline bool ADMissionStateIsTerminal(EADMissionState State)
{
	return State == EADMissionState::Completed
		|| State == EADMissionState::Failed
		|| State == EADMissionState::Cancelled;
}

/**
 * Controlled transition table. Legal moves:
 * Locked->Available, Available->Active, Available->Locked (prereq lost),
 * Active->Completed, Active->Failed, Active->Cancelled,
 * Completed/Failed/Cancelled->Available (restart, definition must allow it).
 */
inline bool ADMissionCanTransition(EADMissionState From, EADMissionState To)
{
	switch (From)
	{
	case EADMissionState::Locked:
		return To == EADMissionState::Available;
	case EADMissionState::Available:
		return To == EADMissionState::Active || To == EADMissionState::Locked;
	case EADMissionState::Active:
		return To == EADMissionState::Completed
			|| To == EADMissionState::Failed
			|| To == EADMissionState::Cancelled;
	case EADMissionState::Completed:
	case EADMissionState::Failed:
	case EADMissionState::Cancelled:
		return To == EADMissionState::Available;
	default:
		return false;
	}
}
