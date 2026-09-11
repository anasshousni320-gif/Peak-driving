// ADMissionDebugComponent.h - Test-only mission debug display.
// Location: Source/ApexDrive/Missions/ADMissionDebugComponent.h
//
// Attach to the mission manager (or any actor in the level). Renders the
// active mission / objective / timer / finish-reason block via on-screen
// messages at 4 Hz. Never drives gameplay. Fully gated: shipping builds
// compile it out, dev builds additionally require bShowDebugOverlays.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Missions/ADMissionTypes.h"
#include "ADMissionDebugComponent.generated.h"

class AADMissionManager;

/**
 * UADMissionDebugComponent - on-screen mission state for framework testing.
 * Future mission HUD reads AADMissionManager directly; this component is the
 * stopgap debug view (§25) and stays out of shipping.
 */
UCLASS(ClassGroup = (ApexDrive), meta = (BlueprintSpawnableComponent))
class UADMissionDebugComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UADMissionDebugComponent();

	//~ UActorComponent interface
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Local kill switch (master remains UADDeveloperSettings::bShowDebugOverlays). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Missions|Debug")
	bool bEnableMissionDebug = true;

	/** Latest telemetry snapshot (readable for automated checks). */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Missions|Debug")
	FADMissionTelemetry GetLastTelemetry() const { return LastTelemetry; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(EEndPlayReason::Type EndPlayReason) override;

private:
	/** One-line transition log (state changes only, never per-frame). */
	UFUNCTION()
	void HandleMissionStateChanged(FName MissionID, EADMissionState NewState);

	UFUNCTION()
	void HandleObjectiveUpdated(FName MissionID, FName ObjectiveID, EADMissionObjectiveState NewState);

	/** Pushes the 4 Hz on-screen block. */
	void DrawDebugBlock(AADMissionManager* Manager);

	TWeakObjectPtr<AADMissionManager> CachedManager = nullptr;
	FADMissionTelemetry LastTelemetry;
};
