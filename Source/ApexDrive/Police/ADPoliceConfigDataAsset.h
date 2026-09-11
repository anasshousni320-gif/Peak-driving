// ADPoliceConfigDataAsset.h - Data-driven police & event configuration.
// Location: Source/ApexDrive/Police/ADPoliceConfigDataAsset.h
//
// One asset (DA_Police_*) feeds police AI, the wanted system, spawning and
// the event manager. No tunables live in C++ (CodingStandards 5).
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Police/ADPoliceTypes.h"
#include "ADPoliceConfigDataAsset.generated.h"

// Layering: pawn classes referenced generically; actuation goes through the
// Core-owned IADTrafficControllable interface. No Vehicles/ includes here.

/**
 * UADPoliceConfigDataAsset - all Step 9 tuning in one data asset.
 * Config only; C++ consumes, never writes.
 */
UCLASS(BlueprintType)
class UADPoliceConfigDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	//~ Detection ------------------------------------------------------------------
	/** Visual range in cm (distance-only this step; LOS trace is the extension). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Police|Detection", meta = (ClampMin = "500.0"))
	float SightRadiusCM = 6000.0f;

	/** Beyond this the target counts as lost (hysteresis over SightRadius). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Police|Detection", meta = (ClampMin = "500.0"))
	float LoseSightRadiusCM = 9000.0f;

	/** Heat per second while any unit sees the player. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Police|Detection", meta = (ClampMin = "0.0"))
	float DetectHeatPerSecond = 6.0f;

	//~ Wanted -----------------------------------------------------------------------
	/** Ascending levels (validated); empty = wanted system stays Clear. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Police|Wanted")
	TArray<FADWantedLevelDef> WantedLevels;

	/** Heat above 0 that only marks suspicion (below level 1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Police|Wanted", meta = (ClampMin = "0.0"))
	float SuspicionThreshold = 10.0f;

	/** Quiet seconds before CoolingDown may start after a search expires. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Police|Wanted", meta = (ClampMin = "0.0"))
	float ClearCooldownSeconds = 8.0f;

	//~ Driving ------------------------------------------------------------------------
	/** Pursuit speed cap in km/h (0 = uncapped). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Police|Driving", meta = (ClampMin = "0.0"))
	float PursuitMaxKMH = 150.0f;

	/** Patrol speed cap in km/h (0 = uncapped). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Police|Driving", meta = (ClampMin = "0.0"))
	float PatrolMaxKMH = 60.0f;

	/** Desired gap to the pursued vehicle in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Police|Driving", meta = (ClampMin = "100.0"))
	float FollowDistanceCM = 800.0f;

	/** Arrival radius for waypoints/incidents in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Police|Driving", meta = (ClampMin = "100.0"))
	float ArriveRadiusCM = 600.0f;

	/** Search orbit radius around the last-known position in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Police|Driving", meta = (ClampMin = "500.0"))
	float SearchOrbitRadiusCM = 2500.0f;

	//~ Spawning -------------------------------------------------------------------------
	/** Police pawn class (BP child of AADVehicle; must implement IADTrafficControllable). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Police|Spawning")
	TSubclassOf<AActor> PoliceVehicleClass = nullptr;

	/** Blocker pawn class for road-blocking events (same contract). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Police|Spawning")
	TSubclassOf<AActor> BlockerVehicleClass = nullptr;

	/** Hard cap on live police units (pursuit + patrol). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Police|Spawning", meta = (ClampMin = "1"))
	int32 MaxActivePolice = 6;

	/** Standing patrol units while Clear. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Police|Spawning", meta = (ClampMin = "0"))
	int32 PatrolCount = 2;

	/** Spawn ring around the player in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Police|Spawning", meta = (ClampMin = "1000.0"))
	float SpawnDistanceCM = 8000.0f;

	/** Despawn beyond this distance in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Police|Spawning", meta = (ClampMin = "5000.0"))
	float DespawnDistanceCM = 25000.0f;

	//~ Events -----------------------------------------------------------------------------
	/** Event catalogue (empty disables spawning; placed events still work). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Police|Events")
	TArray<FADEventDef> EventDefs;

	/** Concurrent active-event cap. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Police|Events", meta = (ClampMin = "1"))
	int32 MaxActiveEvents = 3;

	/** Seconds between spawn attempts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Police|Events", meta = (ClampMin = "1.0"))
	float EventCheckIntervalSeconds = 8.0f;

	/** Spawn band around the player in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Police|Events", meta = (ClampMin = "1000.0"))
	float EventSpawnMinCM = 4000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Police|Events", meta = (ClampMin = "2000.0"))
	float EventSpawnMaxCM = 12000.0f;

	//~ Interface ----------------------------------------------------------------------------
	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	/** Data validation (no world needed; used by automation tests). */
	bool ValidateConfig(FString& OutError) const;

	/** Fills stock wanted levels + events for quick tests (editor helper). */
	void EnsureDefaultContent();
};
