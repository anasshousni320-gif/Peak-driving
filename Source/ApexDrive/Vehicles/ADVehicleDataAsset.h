// ADVehicleDataAsset.h - Data-driven vehicle configuration.
// Location: Source/ApexDrive/Vehicles/ADVehicleDataAsset.h
//
// Step 3 scope: full handling configuration, organized in categories.
//
// C++ vs Chaos split (see Documentation/VehicleHandling/HandlingProfiles.md):
// - ApexDrive C++ applies/uses:  Mass, CenterOfMassOffset, IdleRPM guard,
//   MaxSpeed limiter, SteeringResponse/ReturnSpeed + curve, TractionControl,
//   ABS, StabilityAssist, gear-state queries.
// - Chaos (set in the vehicle Blueprint from these values, verified members):
//   EngineSetup(Mass-equivalent chassis params are Chaos-internal), wheel
//   setups (friction/suspension per wheel), differential (drive type),
//   SteeringSetup.MaxSteeringAngle, DragCoefficient, DownforceCoefficient.
//   Chaos consumes MaxRPM/IdleRPM/TorqueCurve/Gears/ShiftSpeed internally via
//   its engine+transmission configs.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ADVehicleTypes.h"
#include "ADVehicleDataAsset.generated.h"

/**
 * UADVehicleDataAsset - one asset per vehicle (DA_Vehicle_*).
 * Config only, no gameplay state. Categorized for designer readability.
 */
UCLASS(BlueprintType)
class UADVehicleDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	//~ Identity ---------------------------------------------------------------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle")
	FText DisplayName = FText::FromString(TEXT("Placeholder Vehicle"));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle")
	EADVehicleType VehicleType = EADVehicleType::Sedan;

	//~ Mass & center of mass (C++ applies to Chaos) ----------------------------
	/** Kilograms. Applied to UChaosVehicleMovementComponent::Mass on BeginPlay. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Mass", meta = (ClampMin = "1.0"))
	float VehicleMass = 1500.0f;

	/** Local-space COM offset (x=forward, y=right, z=up, cm). Applied via CenterOfMassOverride. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Mass")
	FVector CenterOfMassOffset = FVector::ZeroVector;

	//~ Engine (Chaos consumes via EngineSetup; C++ reads RPM for guards) -------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Engine", meta = (ClampMin = "100.0"))
	float EngineTorque = 400.0f;

	/** RPM. Chaos uses it internally; C++ uses MaxRPM for the speed limiter fallback. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Engine", meta = (ClampMin = "1000.0"))
	float MaxRPM = 6500.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Engine", meta = (ClampMin = "500.0", ClampMax = "5000.0"))
	float IdleRPM = 900.0f;

	/** 0..1 fraction of MaxRPM where automatic upshifts happen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Engine", meta = (ClampMin = "0.3", ClampMax = "1.0"))
	float ShiftUpRPMFraction = 0.9f;

	/** 0..1 fraction of MaxRPM below which automatic downshifts happen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Engine", meta = (ClampMin = "0.1", ClampMax = "0.8"))
	float ShiftDownRPMFraction = 0.35f;

	//~ Transmission (Chaos consumes via TransmissionSetup; C++ queries gears) --
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Transmission")
	EADTransmissionType TransmissionType = EADTransmissionType::Automatic;

	/** Driven wheels. C++ uses it to pick traction-control wheels; the Chaos differential setup in BP must match. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Transmission")
	EADVehicleDriveType DriveType = EADVehicleDriveType::RearWheelDrive;

	/** Forward gear ratios, index 0 = 1st gear. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Transmission", meta = (ClampMin = "0.05"))
	TArray<float> GearRatios;

	/** Reverse gear ratio (single reverse gear). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Transmission", meta = (ClampMin = "0.05"))
	float ReverseGearRatio = 3.2f;

	/** Final drive multiplier applied to every gear. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Transmission", meta = (ClampMin = "1.0"))
	float FinalDriveRatio = 3.7f;

	/** Seconds an up/downshift takes (torque cut window). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Transmission", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float ShiftTime = 0.35f;

	//~ Steering (C++ computes the commanded value; Chaos clamps to the angle) --
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Steering", meta = (ClampMin = "1.0", ClampMax = "90.0"))
	float MaxSteeringAngle = 35.0f;

	/** How fast steering approaches target (FInterpTo speed), from data asset. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Steering", meta = (ClampMin = "0.1"))
	float SteeringResponseSpeed = 4.0f;

	/** How fast steering returns to center when input releases (usually faster than response). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Steering", meta = (ClampMin = "0.1"))
	float SteeringReturnSpeed = 7.0f;

	/** Speeds (km/h) anchoring the steering curve: fraction of MaxSteeringAngle available. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Steering", meta = (ClampMin = "0.0"))
	float SteeringCurveLowSpeedKMH = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Steering", meta = (ClampMin = "1.0"))
	float SteeringCurveHighSpeedKMH = 140.0f;

	/** Available steering fraction at SteeringCurveHighSpeedKMH (0..1, < 1 for stability). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Steering", meta = (ClampMin = "0.05", ClampMax = "1.0"))
	float SteeringCurveHighSpeedFraction = 0.35f;

	//~ Brakes & handbrake (Chaos consumes brake configs; C++ uses strengths for assist scaling)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Brakes", meta = (ClampMin = "0.0"))
	float BrakeStrength = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Brakes", meta = (ClampMin = "0.0"))
	float HandbrakeStrength = 3.0f;

	/** Handbrake bias toward the rear axle (0 = front, 1 = rear-only). C++-side assist scaling. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Brakes", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float HandbrakeRearBias = 1.0f;

	/** km/h threshold below which full brake input may transition to reverse. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Brakes", meta = (ClampMin = "0.0"))
	float ReverseTransitionSpeedKMH = 3.0f;

	//~ Grip & assists (C++-managed via wheel states and input shaping) ---------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Grip & Assists")
	bool bTractionControlEnabled = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Grip & Assists", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float TractionControlStrength = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Grip & Assists")
	bool bABSEnabled = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Grip & Assists", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ABSStrength = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Grip & Assists")
	bool bStabilityAssistEnabled = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Grip & Assists", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float StabilityAssistStrength = 0.5f;

	/** Yaw-rate (rad/s) above which stability assist intervenes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Grip & Assists", meta = (ClampMin = "0.1", ClampMax = "5.0"))
	float StabilityYawRateThreshold = 1.6f;

	/** Slip fraction (0..1) above which traction control clamps throttle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Grip & Assists", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float TractionControlSlipThreshold = 0.35f;

	/** Forward/lateral grip shape inputs for Chaos wheel BP setup (documentational here). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Grip & Assists", meta = (ClampMin = "0.1"))
	float ForwardGrip = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Grip & Assists", meta = (ClampMin = "0.1"))
	float LateralGrip = 1.0f;

	//~ Speed limits & engine braking -------------------------------------------
	/** km/h. 0 = no limiter. Enforced by clamping throttle (C++). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Speed", meta = (ClampMin = "0.0"))
	float MaxSpeedKMH = 180.0f;

	/** 0..1 engine braking strength; applied as idle brake input. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Speed", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float EngineBraking = 0.15f;

	//~ Suspension & anti-roll (documentational for the Blueprint's wheel setups;
	//  per-wheel application happens in Chaos wheel configs, see BP wizard)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Suspension", meta = (ClampMin = "0.1"))
	float SuspensionStiffness = 20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Suspension", meta = (ClampMin = "0.0"))
	float SuspensionDamping = 1.5f;

	/** cm of suspension travel. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Suspension", meta = (ClampMin = "1.0"))
	float SuspensionTravel = 25.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Suspension", meta = (ClampMin = "0.0"))
	float AntiRollStrength = 0.5f;

	/** Convenience: fill GearRatios with a sane 6-speed set for quick tests. */
	void EnsureDefaultGears()
	{
		if (GearRatios.Num() == 0)
		{
			GearRatios = { 3.8f, 2.6f, 1.9f, 1.45f, 1.15f, 0.95f };
		}
	}
};
