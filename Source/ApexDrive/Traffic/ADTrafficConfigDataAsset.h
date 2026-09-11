// ADTrafficConfigDataAsset.h - Data-driven traffic system configuration.
// Location: Source/ApexDrive/Traffic/ADTrafficConfigDataAsset.h
//
// One asset (DA_Traffic_*) feeds the whole traffic system: density targets,
// vehicle set, driving behavior, spawning/despawning ranges and light
// timings. The traffic manager/controller consume these values; nothing in
// the traffic C++ hardcodes tunables (Step 6 §29).
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ADTrafficConfigDataAsset.generated.h"

// NOTE (layering): no Vehicles/ includes here. Pawn classes are referenced
// generically; the manager casts through the Core-owned IADTrafficControllable
// interface (ProjectArchitecture §4). Any AADVehicle child qualifies.

/** One entry of the spawnable traffic vehicle set. */
USTRUCT(BlueprintType)
struct FADTrafficVehicleTypeEntry
{
	GENERATED_BODY()

	/** Vehicle pawn class to spawn (a BP child of AADVehicle; must implement IADTrafficControllable). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic")
	TSubclassOf<AActor> PawnClass = nullptr;

	/** Relative spawn weight (0 disables the entry; weights need not sum to 1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic", meta = (ClampMin = "0.0", ClampMax = "100.0"))
	float RelativeWeight = 1.0f;
};

/**
 * UADTrafficConfigDataAsset - all traffic tuning in one data asset.
 * Config only; no runtime state. C++ consumes, never writes.
 */
UCLASS(BlueprintType)
class UADTrafficConfigDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	//~ Population / density ----------------------------------------------------
	/** Active-vehicle targets per density preset (the manager owns counts). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Density", meta = (ClampMin = "0"))
	int32 TargetVehiclesLow = 4;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Density", meta = (ClampMin = "0"))
	int32 TargetVehiclesMedium = 10;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Density", meta = (ClampMin = "0"))
	int32 TargetVehiclesHigh = 20;

	/** Absolute cap regardless of density (performance budget). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Density", meta = (ClampMin = "1"))
	int32 MaxVehiclesHardCap = 24;

	/** Vehicles spawned per manager update tick (limits spawn spikes). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Density", meta = (ClampMin = "1"))
	int32 MaxSpawnsPerUpdate = 2;

	//~ Vehicle set ----------------------------------------------------------------
	/** Spawnable vehicle classes + weights. Empty set disables spawning (logged). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Vehicles")
	TArray<FADTrafficVehicleTypeEntry> VehicleSet;

	//~ Driving behavior (controller) -------------------------------------------------
	/** Fraction of the lane speed limit traffic cruises at (0.1..1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Driving", meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float TargetSpeedFactor = 0.6f;

	/** Hard ceiling in km/h for traffic target speed (0 = no extra cap). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Driving", meta = (ClampMin = "0.0"))
	float TargetSpeedMaxKMH = 90.0f;

	/** Throttle applied while accelerating (0..1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Driving", meta = (ClampMin = "0.05", ClampMax = "1.0"))
	float ThrottleAmount = 0.5f;

	/** Brake applied while decelerating (0..1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Driving", meta = (ClampMin = "0.05", ClampMax = "1.0"))
	float BrakeAmount = 0.7f;

	/** Comfortable deceleration in cm/s^2 used to compute braking points (500 = ~0.5 g). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Driving", meta = (ClampMin = "50.0", ClampMax = "3000.0"))
	float ComfortableDecelerationCMs2 = 500.0f;

	/** Minimum gap to the vehicle ahead in cm (bumper-to-bumper at standstill). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Driving", meta = (ClampMin = "50.0"))
	float MinFollowingGapCM = 250.0f;

	/** Desired headway time in seconds (speed * headway = following distance). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Driving", meta = (ClampMin = "0.2", ClampMax = "5.0"))
	float FollowingHeadwaySeconds = 1.2f;

	/** How far ahead (cm) a controller scans for the vehicle ahead / obstacles. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Driving", meta = (ClampMin = "200.0"))
	float DetectionRadiusCM = 2000.0f;

	/** Max steering command magnitude per tick toward the lane aim point (0..1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Driving", meta = (ClampMin = "0.05", ClampMax = "1.0"))
	float SteeringGain = 0.6f;

	/** Aim this far ahead along the lane (cm); also the pure-pursuit look-ahead. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Driving", meta = (ClampMin = "100.0"))
	float LookAheadCM = 500.0f;

	/** Max per-vehicle lateral lane offset jitter in cm (believability; seeded per spawn). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Driving", meta = (ClampMin = "0.0", ClampMax = "100.0"))
	float LaneOffsetJitterMaxCM = 25.0f;

	//~ Intersections & lights ----------------------------------------------------------
	/** Master switch: false and every light reads as green (dead-simple rural mode). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Lights")
	bool bEnableTrafficLights = true;

	/** Green phase duration in seconds (default when the intersection has no override). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Lights", meta = (ClampMin = "1.0"))
	float GreenSeconds = 8.0f;

	/** Yellow phase duration in seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Lights", meta = (ClampMin = "0.5"))
	float YellowSeconds = 2.0f;

	/** Red phase duration in seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Lights", meta = (ClampMin = "1.0"))
	float RedSeconds = 8.0f;

	/** Gap left before the stop line when holding at red (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Lights", meta = (ClampMin = "25.0"))
	float StopLineGapCM = 150.0f;

	/** If the vehicle cannot stop within this many seconds of yellow, it proceeds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Lights", meta = (ClampMin = "0.1"))
	float YellowProceedSeconds = 1.5f;

	//~ Stuck handling --------------------------------------------------------------------
	/** Speed (cm/s) below which a vehicle counts as not progressing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Recovery", meta = (ClampMin = "1.0"))
	float StuckSpeedThresholdCMs = 15.0f;

	/** Seconds below StuckSpeedThreshold (while wanting to move) before recovery. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Recovery", meta = (ClampMin = "0.5"))
	float StuckTimeSeconds = 6.0f;

	/** Seconds after a recovery reset before the same vehicle may recover again. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Recovery", meta = (ClampMin = "1.0"))
	float RecoveryCooldownSeconds = 8.0f;

	//~ Spawning / despawning (relative to the player) -------------------------------------
	/** Try to keep traffic within this band ahead of the player (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Spawning", meta = (ClampMin = "500.0"))
	float SpawnDistanceAheadCM = 12000.0f;

	/** And behind the player (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Spawning", meta = (ClampMin = "500.0"))
	float SpawnDistanceBehindCM = 8000.0f;

	/** Despawn traffic farther than this from the player (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Spawning", meta = (ClampMin = "1000.0"))
	float DespawnDistanceCM = 25000.0f;

	/** Spawn safety: no other vehicle within this radius of the spawn point (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Spawning", meta = (ClampMin = "100.0"))
	float SpawnClearanceRadiusCM = 800.0f;

	/** Spawn safety: lane point + this much straight clearance ahead must be free (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Spawning", meta = (ClampMin = "100.0"))
	float SpawnForwardClearanceCM = 1200.0f;

	/** Lane-selection candidates rejected if closer than this to the player (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Spawning", meta = (ClampMin = "0.0"))
	float MinSpawnDistanceFromPlayerCM = 3000.0f;

	/** Manager update period in seconds (centralized update; not per-frame). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Performance", meta = (ClampMin = "0.05"))
	float ManagerUpdateIntervalSeconds = 0.5f;

	/** Controller far-vehicle LOD: above this distance updates run at 1/N ticks. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Performance", meta = (ClampMin = "1000.0"))
	float DistantUpdateDistanceCM = 8000.0f;

	/** Denominator N for distant-vehicle update thinning (2 = every other tick). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Performance", meta = (ClampMin = "2"))
	int32 DistantUpdateDivisor = 3;

	//~ Debug ------------------------------------------------------------------------------
	/** Per-view debug toggles live on the manager (developer-only), not here. */
};
