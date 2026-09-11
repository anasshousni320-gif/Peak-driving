// ADMissionDefinition.h - Data-driven mission definition asset.
// Location: Source/ApexDrive/Missions/ADMissionDefinition.h
//
// One asset per mission (DA_Mission_*). Config only, no runtime state:
// the manager builds UADMissionRuntime instances from these at start time.
// MissionID is the stable save-compatible identity (never renamed once used).
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Missions/ADMissionTypes.h"
#include "ADMissionDefinition.generated.h"

/**
 * UADMissionDefinition - everything a mission needs, authored by designers.
 * C++ consumes; it never writes back into the asset at runtime.
 */
UCLASS(BlueprintType)
class UADMissionDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Stable unique id, e.g. MISSION_DRIVE_001. Save-compatible: never rename. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Missions")
	FName MissionID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Missions")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Missions", meta = (MultiLine = true))
	FText Description;

	/** All must hold for the mission to become Available (empty = always available). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Missions")
	TArray<FADMissionPrerequisite> Prerequisites;

	/** Run sequentially in array order (constraints stay active throughout). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Missions")
	TArray<FADMissionObjectiveDef> Objectives;

	/** Structured result; consumed by future economy/progression systems. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Missions")
	FADMissionReward Rewards;

	/** Mission-level timer in seconds. <= 0 = no timer. Expiry fails the mission. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Missions", meta = (ClampMin = "0.0"))
	float TimeLimitSeconds = 0.0f;

	/** Terminal states may return to Available (via restart) when true. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Missions")
	bool bAllowRestart = true;

	//~ UPrimaryDataAsset interface (CodingStandards 5: stable asset identity)
	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	/** Data validation (no world needed; used by automation tests + editor checks). */
	bool ValidateDefinition(FString& OutError) const;
};
