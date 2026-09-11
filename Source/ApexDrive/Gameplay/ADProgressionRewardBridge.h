// ADProgressionRewardBridge.h - Mission/police/event rewards into progression.
// Location: Source/ApexDrive/Gameplay/ADProgressionRewardBridge.h
//
// Gameplay glue: translates Step 8 mission rewards, Step 9 pursuit escapes
// and event completions into progression primitives. Neither missions, police
// nor progression include each other. No Tick.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Missions/ADMissionTypes.h" // FADMissionReward (glue may know all systems)
#include "Police/ADPoliceTypes.h"
#include "ADProgressionRewardBridge.generated.h"

class AADProgressionManager;

/**
 * AADProgressionRewardBridge - reward wiring for Steps 8/9 into Step 10.
 * Money -> economy; mission completion -> XP table + unlock/vehicle intake;
 * pursuit end after heat -> escape XP; event completion -> event XP.
 */
UCLASS()
class AADProgressionRewardBridge : public AActor
{
	GENERATED_BODY()

public:
	AADProgressionRewardBridge();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(EEndPlayReason::Type EndPlayReason) override;

private:
	/** Step 8 mission rewards: money + completion XP + unlock/vehicle IDs. */
	UFUNCTION()
	void HandleMissionReward(FName MissionID, const FADMissionReward& Reward);

	/** Step 8 completion registry (mission-gated unlocks). */
	UFUNCTION()
	void HandleMissionStateChanged(FName MissionID, EADMissionState NewState);

	/** Step 9 escape bonus: pursuit ends while heat was active. */
	UFUNCTION()
	void HandlePursuitChanged(bool bPursuitActive, int32 PursuerCount);

	/** Step 9 event bonus. */
	UFUNCTION()
	void HandleEventStateChanged(FName EventID, EADDynamicEventState NewState, EADDynamicEventType Type);

	TWeakObjectPtr<AADProgressionManager> ProgressionManager = nullptr;
	bool bHadHeat = false;
};
