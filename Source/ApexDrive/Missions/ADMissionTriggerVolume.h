// ADMissionTriggerVolume.h - Reusable mission start trigger.
// Location: Source/ApexDrive/Missions/ADMissionTriggerVolume.h
//
// Placed in a level, pointed at a DA_Mission_* asset. Detects the player pawn
// entering and asks AADMissionManager to start the mission. Contains no
// mission logic: duplicate starts, busy-manager and Locked states are all
// rejected inside the manager. No Tick, no world scans.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/TriggerBox.h"
#include "ADMissionTriggerVolume.generated.h"

class UADMissionDefinition;

/**
 * AADMissionTriggerVolume - overlap-to-start bridge for one mission.
 */
UCLASS()
class AADMissionTriggerVolume : public ATriggerBox
{
	GENERATED_BODY()

public:
	AADMissionTriggerVolume();

	/** Mission to start on player entry (stable MissionID read from the asset). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Missions")
	TObjectPtr<UADMissionDefinition> MissionDefinition = nullptr;

	/** Start the mission when the player pawn enters. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Missions")
	bool bStartOnPlayerEnter = true;

	/** After one successful start, never fire again (level lifetime). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Missions")
	bool bTriggerOnce = true;

	/** Minimum seconds between start attempts (overlap spam guard). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Missions", meta = (ClampMin = "0.0"))
	float CooldownSeconds = 2.0f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(EEndPlayReason::Type EndPlayReason) override;

private:
	/** Overlap filter: player-controlled pawns only, then delegate to the manager. */
	UFUNCTION()
	void HandleBeginOverlap(AActor* OverlappedActor, AActor* OtherActor);

	bool bHasTriggered = false;
	float LastAttemptWorldTime = -1000.0f;
};
