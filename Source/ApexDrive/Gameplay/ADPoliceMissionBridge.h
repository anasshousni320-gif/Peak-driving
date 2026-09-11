// ADPoliceMissionBridge.h - Mission <-> police wiring (Gameplay glue).
// Location: Source/ApexDrive/Gameplay/ADPoliceMissionBridge.h
//
// The only place that knows Missions/ and Police/ together: subscribes to
// AADMissionManager state changes and forwards configured ones as police
// incidents. Neither system includes the other. No Tick.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Missions/ADMissionTypes.h" // EADMissionState (glue may know both systems)
#include "ADPoliceMissionBridge.generated.h"

class AADMissionManager;
class AADPoliceManager;

/**
 * AADPoliceMissionBridge - data-driven mission-to-police heat wiring.
 * Example: starting MISSION_GETAWAY_01 raises heat; failing a timed mission
 * (fled scene) raises more. Place one next to the mission manager.
 */
UCLASS()
class AADPoliceMissionBridge : public AActor
{
	GENERATED_BODY()

public:
	AADPoliceMissionBridge();

	/** Watched missions (empty = every mission). Stable MissionIDs. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|PoliceBridge")
	TArray<FName> WatchedMissions;

	/** Heat added when a watched mission goes Active. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|PoliceBridge", meta = (ClampMin = "0.0"))
	float StartHeat = 10.0f;

	/** Heat added when a watched mission Fails. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|PoliceBridge", meta = (ClampMin = "0.0"))
	float FailHeat = 15.0f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandleMissionStateChanged(FName MissionID, EADMissionState NewState);

	bool IsWatched(FName MissionID) const;

	TWeakObjectPtr<AADMissionManager> MissionManager = nullptr;
	TWeakObjectPtr<AADPoliceManager> PoliceManager = nullptr;
};
