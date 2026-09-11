// ADDistrictPlayerStart.h - First playable district: player spawn + garage reset point.
// Location: Source/ApexDrive/Gameplay/ADDistrictPlayerStart.h
//
// Gameplay glue (ProjectArchitecture 1/4): the one place that coordinates the
// Core possession flow with the Vehicles pawn for the district. The level's
// AADGameMode spawns the engine default pawn; this actor then places the
// possessable garage vehicle, hands it to AADPlayerController::PossessVehicle
// and serves as the garage reset point. It contains no vehicle behavior and no
// traffic logic - spawn/reset orchestration only.
//
// Concrete AADVehicle coupling is deliberate: the possession contract itself
// (AADPlayerController::PossessVehicle(AADVehicle*)) is typed on the pawn, so
// the coordinator must know the class. Level Blueprint glue moves here so the
// district needs no level-script logic (Step 7 12).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TimerManager.h" // FTimerHandle member
#include "ADDistrictPlayerStart.generated.h"

class AADPlayerController;
class AADVehicle;

/** Fired once the district vehicle exists and the hand-off attempt concluded. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FADDistrictVehicleReady, AADVehicle*, Vehicle);

UCLASS()
class ADDistrictPlayerStart : public AActor
{
	GENERATED_BODY()

public:
	ADDistrictPlayerStart();

	//~ AActor interface
	virtual void Tick(float DeltaSeconds) override;

	/** The garage vehicle (null until BeginPlay placement succeeded). */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|District")
	AADVehicle* GetDistrictVehicle() const { return GarageVehicle; }

	/** Teleports the district vehicle back to the garage pad: upright, stopped,
	 *  input cleared (reuses AADVehicle's full-reset primitive). Does not change
	 *  possession - a player who exited can be re-seated via PossessVehicle. */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|District")
	void ResetVehicleToGarage();

	/** Fired when the garage vehicle is placed and possession was handled
	 *  (immediately, or after the controller-ready retry loop). */
	UPROPERTY(BlueprintAssignable, Category = "ApexDrive|District")
	FADDistrictVehicleReady OnDistrictVehicleReady;

protected:
	virtual void BeginPlay() override;

	/**~ Placement configuration (garage pad) --------------------------------- */

	/** Vehicle pawn class to spawn (BP child of AADVehicle with data + input assets). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|District")
	TSubclassOf<AADVehicle> VehicleClass = nullptr;

	/** Designer-placed vehicle used instead of spawning (VehicleClass ignored
	 *  when set). Level-owned: this actor never destroys it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|District")
	TObjectPtr<AADVehicle> VehicleOverride = nullptr;

	/** Spawn the garage vehicle on BeginPlay (disable for a reset-only pad
	 *  without a spawned vehicle; VehicleOverride is unaffected). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|District")
	bool bSpawnVehicleOnStart = true;

	/** Auto-possess the garage vehicle with the first local player controller. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|District")
	bool bAutoPossessOnStart = true;

	/** Destroy the GameMode's default pawn after a successful possess (it would
	 *  otherwise linger as dead weight / a collision hazard at the spawn). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|District")
	bool bDestroyDefaultPawnOnPossess = true;

	/** Vehicle spawn height above the actor (cm) so it settles onto the pad. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|District", meta = (ClampMin = "0.0"))
	float VehicleSpawnHeightCM = 80.0f;

	/** Yaw offset (deg) relative to the actor rotation: aims the vehicle at the garage exit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|District")
	float VehicleSpawnYawOffsetDeg = 0.0f;

	/**~ Debug (additionally gated by UADDeveloperSettings::bShowDebugOverlays) -- */

	/** Draw the garage pad, exit heading and vehicle link line. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|District|Debug")
	bool bDrawDebug = true;

private:
	/** Resolves the garage vehicle: VehicleOverride, or spawn VehicleClass. */
	AADVehicle* SpawnGarageVehicle();

	/** World transform of the garage vehicle slot (actor pose + yaw/height offsets). */
	FTransform GetPadTransform() const;

	/** Full vehicle reset onto the pad (shared by placement and garage reset). */
	void PlaceVehicleAtPad(AADVehicle* Vehicle);

	/** Possesses with the local player controller; retries on a short timer
	 *  until a controller exists (GameMode pawn spawn is not ordered vs us). */
	void TryIntroduceVehicleToPlayer();

	/** Schedules the next TryIntroduceVehicleToPlayer attempt (logs once on timeout). */
	void RequestIntroduceRetry();

	/** Marks the hand-off complete, clears the retry timer and broadcasts
	 *  OnDistrictVehicleReady (idempotent). */
	void FinishHandOff();

	/** Retry handle for the controller-ready loop. */
	FTimerHandle IntroduceRetryHandle;

	/** Hand-off attempts made so far. */
	int32 IntroduceAttempts = 0;

	/** The garage vehicle this actor placed (or the override). */
	UPROPERTY()
	TObjectPtr<AADVehicle> GarageVehicle = nullptr;

	/** True once the ready hand-off completed (possess done or not requested). */
	bool bInitialHandOffDone = false;
};
