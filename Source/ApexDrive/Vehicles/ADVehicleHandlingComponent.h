// ADVehicleHandlingComponent.h - Handling assistance and steering shaping.
// Location: Source/ApexDrive/Vehicles/ADVehicleHandlingComponent.h
//
// Scope guard: this component SHAPES the driver input and monitors wheel
// state; it never touches keys and never reimplements Chaos physics.
// All tuning comes from UADVehicleDataAsset.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ADVehicleTypes.h"
#include "Core/ADVehicleModifiers.h"
#include "ADVehicleHandlingComponent.generated.h"

class UADVehicleDataAsset;
class UChaosWheeledVehicleMovementComponent;

/**
 * UADVehicleHandlingComponent
 *
 * Responsibilities (all input->command shaping, no physics re-implementation):
 * - Speed-sensitive steering with response/return smoothing (Part 5).
 * - Traction control / ABS / stability assist (Part 6), data-asset gated.
 * - Max-speed limiter via throttle clamp.
 * - Reverse transition guard (no instant reverse at speed).
 * - Reset state capture (Part 8) - restores transform + clears state.
 */
UCLASS(ClassGroup = (ApexDrive), meta = (BlueprintSpawnableComponent))
class UADVehicleHandlingComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UADVehicleHandlingComponent();

	//~ UActorComponent interface
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** The data asset this component reads. Assigned by AADVehicle on BeginPlay. */
	void Configure(UADVehicleDataAsset* InVehicleData, UChaosWheeledVehicleMovementComponent* InMovement);

	//~ Steering pipeline (Part 5) ------------------------------------------------
	/**
	 * Shapes raw steering into the commanded value:
	 * 1. speed-sensitive availability fraction (curve, low speed = full angle)
	 * 2. FInterpTo with SteeringResponseSpeed (on input) or SteeringReturnSpeed
	 *    (when the raw input is released - "return to center")
	 * Returns the value in [-1, 1] to feed Chaos SetSteeringInput.
	 */
	float ComputeSteering(float RawSteering, float DeltaTime, float ForwardSpeedCMs);

	//~ Assists (Part 6) ------------------------------------------------------------
	/** Traction control: clamps the smoothed throttle when driven wheels slip. Returns adjusted throttle. */
	float ApplyTractionControl(float SmoothedThrottle, float DeltaTime);

	/** ABS: reduces effective brake input while the braked wheels are skidding. Returns adjusted brake. */
	float ApplyABS(float SmoothedBrake, float DeltaTime);

	/** Stability assist: counter-steers against excessive yaw. Returns steering adjustment in [-1,1]. */
	float ApplyStabilityAssist(float DeltaTime);

	//~ Speed & reverse guards ---------------------------------------------------------
	/** Max-speed limiter: returns throttle after clamping near MaxSpeedKMH. */
	float ApplySpeedLimiter(float SmoothedThrottle) const;

	/** True while forward speed makes reverse unsafe (above ReverseTransitionSpeedKMH). */
	bool ShouldBlockReverse() const;

	/** True when brake input may now transition into reverse (stopped or slow). */
	bool CanTransitionToReverse() const;

	/** Caches the smoothed propulsion values from AADVehicle for assist evaluation. */
	void SetPropulsionInputs(float InSmoothedThrottle, float InSmoothedBrake);

	/**
	 * Stat modifiers (Step 10 plumbing): multiplicative scaling of the stock
	 * data-asset behavior. Pure data in, no upgrade/ownership concepts here.
	 * Defaults to stock (identity); applied at every read point below.
	 */
	void SetStatModifiers(const FADVehicleStatModifiers& InModifiers) { StatModifiers = InModifiers; }
	const FADVehicleStatModifiers& GetStatModifiers() const { return StatModifiers; }

	//~ Reset (Part 8) --------------------------------------------------------------------
	/** Captures transform for the development reset. Called by AADVehicle::BeginPlay. */
	void CaptureResetState();

	/** Development reset (R key): upright at spawn, velocities zeroed, state cleared. */
	void ResetVehicleState();

	/** Clears shaped-input/assist state WITHOUT touching transform. Used on unpossess. */
	void ResetHandlingState();

	//~ Debug snapshot (Part 9) -------------------------------------------------------------
	struct FHandlingDebug
	{
		float TractionControlIntervention = 0.0f;	// 0..1 last frame
		float ABSIntervention = 0.0f;				// 0..1 last frame
		float StabilityIntervention = 0.0f;			// 0..1 last frame
		float MaxDrivenWheelSlip = 0.0f;			// 0..1 (is_slipping magnitude)
		float MaxWheelSkid = 0.0f;					// 0..1 (is_skidding magnitude)
		bool bAnyWheelInContact = false;
	};
	const FHandlingDebug& GetDebugSnapshot() const { return Debug; }

	/** Gathers wheel contact/slip/skid from Chaos into the debug snapshot. */
	void SampleWheelState();

private:
	/** Yaw rate magnitude in rad/s from the owning vehicle's angular velocity. */
	float GetYawRateMagnitude() const;

	UPROPERTY()
	TObjectPtr<UADVehicleDataAsset> VehicleData = nullptr;

	UPROPERTY()
	TWeakObjectPtr<UChaosWheeledVehicleMovementComponent> Movement = nullptr;

	// Steering state
	float SmoothedSteering = 0.0f;

	// Assist state
	float SmoothedThrottle = 0.0f;	// cached by AADVehicle via SetPropulsionInputs
	float SmoothedBrake = 0.0f;

	/** Active stat scaling (identity = stock data-asset behavior). */
	FADVehicleStatModifiers StatModifiers;

	// Reset state
	FTransform CapturedTransform;
	bool bHasCapturedTransform = false;

	// Debug snapshot
	FHandlingDebug Debug;
};
