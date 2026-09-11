// ADVehicle.h - Base Chaos vehicle pawn.
// Location: Source/ApexDrive/Vehicles/ADVehicle.h
//
// UE 5.3 verified API base (Epic API docs, ChaosVehicles module):
//   AWheeledVehiclePawn : APawn
//     - GetVehicleMovement() / GetVehicleMovementComponent() -> UChaosVehicleMovementComponent*
//   UChaosVehicleMovementComponent:
//     - SetThrottleInput(0..1), SetBrakeInput(0..1), SetSteeringInput(-1..1),
//       SetHandbrakeInput(bool), SetTargetGear(int32, bool), GetForwardSpeed(),
//       GetCurrentGear(), ResetVehicleState(), Mass, CenterOfMassOverride
//   UChaosWheeledVehicleMovementComponent:
//     - GetWheelState(int) -> FWheelStatus, GetEngineRotationSpeed(),
//       GetNumWheels()
#pragma once

#include "CoreMinimal.h"
#include "WheeledVehiclePawn.h"
#include "ADVehicleTypes.h"
#include "Core/ADTrafficControllable.h"
#include "Core/ADVehicleModifiers.h"
#include "ADVehicle.generated.h"

class UChaosVehicleMovementComponent;
class UChaosWheeledVehicleMovementComponent;
class UADVehicleDataAsset;
class UADVehicleInputComponent;
class UADVehicleTelemetryComponent;
class UADVehicleHandlingComponent;
class UADVehicleCameraComponent;
class UADVehicleAudioComponent;
class UADVehicleVFXComponent;
class UADVehicleFeedbackComponent;
class UPrimitiveComponent;
struct FHitResult;

/**
 * AADVehicle - base class for every ApexDrive vehicle.
 *
 * Responsibilities:
 * - Own the driver input state and expose it (FADVehicleInputState).
 * - Per-frame movement pipeline: raw input -> steering shaping/assists
 *   (UADVehicleHandlingComponent) -> UChaosVehicleMovementComponent setters.
 * - Reverse/brake mode selection (S = brake while moving, reverse when slow).
 * - Development reset (R) and development-only debug display/visualization.
 * - Implement IADTrafficControllable (Core) so the traffic system (Step 6)
 *   can command this pawn through the interface without a layer violation:
 *   traffic writes the same FADVehicleInputState the player input writes.
 *
 * NOT its responsibility: camera, missions, traffic DECISIONS, damage, UI, audio.
 * No handling numbers are hardcoded here - everything reads the data asset.
 */
UCLASS(Abstract)
class AADVehicle : public AWheeledVehiclePawn, public IADTrafficControllable, public IADStatModifiable
{
	GENERATED_BODY()

public:
	AADVehicle(const FObjectInitializer& ObjectInitializer);

	//~ AActor interface
	virtual void Tick(float DeltaSeconds) override;
protected:
	virtual void BeginPlay() override;
public:
	//~ APawn input pipeline -----------------------------------------------
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	//~ Vehicle input API ----------------------------------------------------
	/** Overwrites the raw driver input (clamped). Test/AI entry point. */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Vehicle")
	void SetVehicleInput(const FADVehicleInputState& NewInput);

	/** Current raw driver input (by value: UFUNCTIONs cannot return references). */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Vehicle")
	FADVehicleInputState GetVehicleInput() const;

	/** Zeros the driver input immediately. */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Vehicle")
	void ResetVehicleInput();

	/** True while a player possesses this vehicle (AI possession excluded). */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Vehicle")
	bool IsVehicleControlledByPlayer() const;

	//~ Movement/telemetry API --------------------------------------------------
	/** Ground speed magnitude in cm/s. */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Vehicle")
	float GetVehicleSpeed() const;

	/** Signed forward speed in cm/s (negative when reversing). */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Vehicle")
	float GetVehicleForwardSpeed() const;

	/** Chaos movement component (may be null before BeginPlay or in invalid setups). */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Vehicle")
	UChaosVehicleMovementComponent* GetVehicleMovementComponent() const;

	/** Wheeled specialization (wheel states, engine speed). Null if setup invalid. */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Vehicle")
	UChaosWheeledVehicleMovementComponent* GetWheeledMovementComponent() const;

	/** Currently commanded Chaos gear (-1 reverse, 0 neutral, 1+ forward). */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Vehicle")
	int32 GetCurrentGear() const;

	/** Engine speed in RPM from the Chaos simulation. */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Vehicle")
	float GetEngineRPM() const;

	/** True while the S input is driving the vehicle backwards. */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Vehicle")
	bool IsInReverseMode() const { return bInReverseMode; }

	//~ Configuration & components -------------------------------------------
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Vehicle")
	const UADVehicleDataAsset* GetVehicleData() const { return VehicleData; }

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Vehicle")
	UADVehicleInputComponent* GetVehicleInputComponent() const { return VehicleInputComponent; }

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Vehicle")
	UADVehicleTelemetryComponent* GetVehicleTelemetryComponent() const { return VehicleTelemetryComponent; }

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Vehicle")
	UADVehicleHandlingComponent* GetVehicleHandlingComponent() const { return VehicleHandlingComponent; }

	/** Fired when the driver presses the exit action. */
	UPROPERTY(BlueprintAssignable, Category = "ApexDrive|Vehicle")
	FADVehicleExitAction OnExitVehicleRequested;

	/** Fired when the development reset action (R) is pressed. */
	UPROPERTY(BlueprintAssignable, Category = "ApexDrive|Vehicle")
	FADVehicleResetAction OnVehicleResetRequested;

	/** Fired when the chassis hits something (placeholder impact estimate). */
	UPROPERTY(BlueprintAssignable, Category = "ApexDrive|Vehicle")
	FADVehicleImpact OnVehicleImpact;

	//~ IADTrafficControllable (Step 6) -----------------------------------------
	// Traffic drives the pawn through the standard input state; see Core/
	// ADTrafficControllable.h. No player-only hacks: the pipeline is identical.
	virtual void TrafficApplyCommand(const FADTrafficCommand& Command) override;
	virtual float TrafficGetForwardSpeedCMs() const override;
	virtual float TrafficGetSpeedCMs() const override;
	virtual FVector TrafficGetVelocity() const override;
	virtual bool TrafficIsPlayerControlled() const override;
	virtual bool TrafficIsStaticObstacle() const override;
	virtual float TrafficGetBoundingRadiusCM() const override;
	virtual void TrafficOnSpawnedAsTraffic() override;
	virtual void TrafficResetToLane(const FTransform& LaneTransform) override;
	virtual bool TrafficIsRecovering() const override;

	/** True once TrafficOnSpawnedAsTraffic ran (traffic-owned vehicle). */
	bool IsTrafficVehicle() const { return bIsTrafficVehicle; }

	//~ IADStatModifiable (Step 10) -----------------------------------------------
	// Upgrade plumbing only: forwards the combined set to the handling
	// component (steering/grip/top-speed) and stores it for the movement
	// pipeline (engine/brake). No upgrade, shop or ownership concepts here.
	virtual void ApplyStatModifiers(const FADVehicleStatModifiers& Modifiers) override;
	virtual void ClearStatModifiers() override;

	/** Currently applied stat scaling (stock when untouched). */
	const FADVehicleStatModifiers& GetActiveStatModifiers() const { return ActiveStatModifiers; }

protected:
	/** Config asset assigned per vehicle in Blueprint children (BP_TestVehicle). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ApexDrive|Vehicle")
	TObjectPtr<UADVehicleDataAsset> VehicleData = nullptr;

	/**~ APawn interface */
	virtual void UnPossessed() override;

private:
	//~ Input relays ------------------------------------------------------------
	UFUNCTION()
	void HandleExitAction();

	UFUNCTION()
	void HandleCameraAction();

	/** Relays processed look input to the camera component (Step 5 orbit).
	 *  Look input is camera-only: the movement pipeline never reads it. */
	UFUNCTION()
	void HandleLookInput(FVector2D LookAxis);

	UFUNCTION()
	void HandleResetAction();

	//~ Movement pipeline --------------------------------------------------------
	/** Runs the full raw-input -> Chaos command pipeline for one frame. */
	void UpdateMovement(float DeltaSeconds);

	/** Development-only on-screen debug + optional debug drawing. */
	void DrawVehicleDebug() const;

	/** Input collection (Enhanced Input bindings live here). */
	UPROPERTY(VisibleAnywhere, Category = "ApexDrive|Vehicle")
	TObjectPtr<UADVehicleInputComponent> VehicleInputComponent = nullptr;

	/**~ Presentation (Step 4) - kept out of the movement pipeline. */
	UPROPERTY(VisibleAnywhere, Category = "ApexDrive|Vehicle")
	TObjectPtr<UADVehicleCameraComponent> VehicleCameraComponent = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "ApexDrive|Vehicle")
	TObjectPtr<UADVehicleAudioComponent> VehicleAudioComponent = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "ApexDrive|Vehicle")
	TObjectPtr<UADVehicleVFXComponent> VehicleVFXComponent = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "ApexDrive|Vehicle")
	TObjectPtr<UADVehicleFeedbackComponent> VehicleFeedbackComponent = nullptr;

	/**~ Impact estimation ------------------------------------------------ */
	UFUNCTION()
	void HandleChassisHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	/** Velocity from the previous frame (impact-strength estimate). */
	FVector LastFrameVelocity = FVector::ZeroVector;

	/** Read-only movement telemetry for UI/audio/camera/missions later. */
	UPROPERTY(VisibleAnywhere, Category = "ApexDrive|Vehicle")
	TObjectPtr<UADVehicleTelemetryComponent> VehicleTelemetryComponent = nullptr;

	/** Input shaping + assists + reset state. */
	UPROPERTY(VisibleAnywhere, Category = "ApexDrive|Vehicle")
	TObjectPtr<UADVehicleHandlingComponent> VehicleHandlingComponent = nullptr;

	// Movement pipeline state
	float SmoothedThrottle = 0.0f;
	float SmoothedBrake = 0.0f;
	bool bInReverseMode = false;

	/** Upgrade scaling for the movement pipeline (identity = stock). */
	FADVehicleStatModifiers ActiveStatModifiers;

	/**~ Traffic state (Step 6) -------------------------------------------------- */
	/** Parked/static vehicles (blockers) are configured per BP child. */
	UPROPERTY(EditDefaultsOnly, Category = "ApexDrive|Traffic")
	bool bStaticTrafficObstacle = false;

	/** Set by TrafficOnSpawnedAsTraffic; never set for player vehicles. */
	bool bIsTrafficVehicle = false;

	/** World time of the last TrafficResetToLane (recovery grace window). */
	float TrafficRecoveryTimeSeconds = -1000.0f;

	/** Cached TrafficGetBoundingRadiusCM value; < 0 means "not computed yet". */
	mutable float CachedBoundingRadiusCM = -1.0f;

	/** Last gear observed (for change logging only). */
	int32 LastLoggedGear = 0;
};
