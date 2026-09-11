// ADMissionLocationMarker.h - Reusable data-driven mission location.
// Location: Source/ApexDrive/Missions/ADMissionLocationMarker.h
//
// Designers place these instead of hardcoding coordinates: objectives resolve
// TargetActorTag against the marker's LocationTag. Contains no mission logic.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ADMissionLocationMarker.generated.h"

/**
 * AADMissionLocationMarker - named point (+radius) objectives can target.
 * The manager/objectives read it; it never drives anything itself.
 */
UCLASS()
class AADMissionLocationMarker : public AActor
{
	GENERATED_BODY()

public:
	AADMissionLocationMarker();

	/** Stable tag objectives reference (e.g. MISSION_DRIVE_001_DEST). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Missions")
	FName LocationTag = NAME_None;

	/** Arrival/area radius in cm (objectives may override via their own RadiusCM). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Missions", meta = (ClampMin = "0.0"))
	float RadiusCM = 500.0f;

	FName GetLocationTag() const { return LocationTag; }

	/** Finds the first marker carrying the tag (null when absent). */
	static AADMissionLocationMarker* FindMarker(UWorld* World, FName Tag);

protected:
	virtual void BeginPlay() override;
};
