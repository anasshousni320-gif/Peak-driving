// ADVehicleDebugComponent.h - Development-only vehicle debug tooling.
// Location: Source/ApexDrive/Debug/ADVehicleDebugComponent.h
//
// Scope: observes the vehicle (telemetry + handling components) and draws
// development-only visualizers and run measurements. Never controls the
// vehicle. Everything is inactive in shipping builds and additionally gated
// by UADDeveloperSettings::bShowDebugOverlays plus per-view toggles.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ADVehicleDebugComponent.generated.h"

class AADVehicle;
class UADVehicleTelemetryComponent;
class UADVehicleHandlingComponent;
struct FADVehicleTelemetrySnapshot;

/** Result of one timed track run (0-100 / braking / peak Gs). */
USTRUCT(BlueprintType)
struct FADTrackRunResult
{
	GENERATED_BODY()

	/** True when EndRun produced a measurement. */
	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Debug")
	bool bCompleted = false;

	/** Highest ground speed reached during the run (km/h). */
	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Debug")
	float MaxSpeedKMH = 0.0f;

	/** Seconds from launch (speed > 1 km/h) to 100 km/h. -1 when 100 was not reached. */
	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Debug")
	float ZeroTo100KMHTime = -1.0f;

	/** Straight-line distance (cm) from the first brake application (> 30% brake) to a full stop. -1 when no brake was applied. */
	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Debug")
	float BrakingDistanceCm = -1.0f;

	/** Highest |lateral G| observed. */
	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Debug")
	float PeakLateralG = 0.0f;

	/** Highest |longitudinal G| observed (accel + brake). */
	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Debug")
	float PeakLongitudinalG = 0.0f;

	/** Wall-clock seconds from StartRun to EndRun. */
	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Debug")
	float DurationSeconds = 0.0f;

	/** Distance driven before the first brake application (cm). */
	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Debug")
	float TotalDistanceCm = 0.0f;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FADTrackRunCompleted, const FADTrackRunResult&, Result);

/**
 * UADVehicleDebugComponent
 *
 * Attached by AADVehicle (dev builds). Provides:
 * - Per-wheel visualizers: contact points (surface-colored), slip/skid
 *   color-coding, suspension travel bars (from FWheelStatus).
 * - Timed track runs: StartRun/EndRun (T key via IA_VehicleRunTimer) measure
 *   max speed, 0-100 km/h time, 100-0 braking distance, peak Gs.
 * - A richer on-screen telemetry block than the pawn's compact HUD line.
 */
UCLASS(ClassGroup = (ApexDrive), meta = (BlueprintSpawnableComponent))
class UADVehicleDebugComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UADVehicleDebugComponent();

	//~ UActorComponent interface
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Called by AADVehicle::BeginPlay. Enables ticking only in dev builds when overlays are on. */
	void Configure(AADVehicle* InVehicle);

	/** Starts a timed run (resets all measurements). */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Debug")
	void StartRun();

	/** Stops the timed run and broadcasts the result. */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Debug")
	void EndRun();

	/** Starts a run if none is active, otherwise ends the active run (T key path). */
	void ToggleRun();

	/** True while a run is being measured. */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Debug")
	bool IsRunActive() const { return bRunActive; }

	/** Last completed run (also broadcast via OnRunCompleted). */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Debug")
	const FADTrackRunResult& GetLastRunResult() const { return LastRunResult; }

	/** Fired by EndRun (Level Blueprint may print/save results). */
	UPROPERTY(BlueprintAssignable, Category = "ApexDrive|Debug")
	FADTrackRunCompleted OnRunCompleted;

	//~ Visualizer toggles (all also require bShowDebugOverlays) -----------------
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Debug|Views")
	bool bDrawWheelContacts = true;

	/** Color-codes contact points by slip (green) -> skid (red). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Debug|Views")
	bool bDrawSlipIndicators = true;

	/** Draws a vertical bar per wheel: normalized suspension travel. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Debug|Views")
	bool bDrawSuspensionTravel = true;

	/** Draws the richer telemetry text block (G forces, surface, assists). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Debug|Views")
	bool bDrawTelemetryBlock = true;

protected:
	virtual void BeginPlay() override;

private:
	/** Draws the enabled visualizers for one frame. */
	void DrawVisualizers(const FADVehicleTelemetrySnapshot& Snapshot);

	/** Updates the run-timing state machine from the current snapshot. */
	void UpdateRunTiming(const FADVehicleTelemetrySnapshot& Snapshot, float DeltaTime);

	/** Pushes the telemetry block via AddOnScreenDebugMessage. */
	void DrawTelemetryBlock(const FADVehicleTelemetrySnapshot& Snapshot);

	/** Color for a surface type (legend also used by wheel contact dots). */
	static FColor GetSurfaceColor(EADSurfaceType SurfaceType);

	/** Surface label text for the telemetry block. */
	static const TCHAR* GetSurfaceName(EADSurfaceType SurfaceType);

	UPROPERTY()
	TWeakObjectPtr<AADVehicle> OwnerVehicle = nullptr;

	TWeakObjectPtr<UADVehicleTelemetryComponent> Telemetry = nullptr;
	TWeakObjectPtr<UADVehicleHandlingComponent> Handling = nullptr;

	//~ Run timing state -----------------------------------------------------------
	bool bRunActive = false;
	float RunElapsedSeconds = 0.0f;
	float RunDistanceCm = 0.0f;
	float BrakingDistanceCm = -1.0f;
	float ZeroTo100KMHTime = -1.0f;
	float MaxSpeedKMH = 0.0f;
	float PeakLateralG = 0.0f;
	float PeakLongitudinalG = 0.0f;
	bool bPassed100KMH = false;

	FADTrackRunResult LastRunResult;
};
