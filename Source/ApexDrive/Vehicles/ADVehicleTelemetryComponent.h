// ADVehicleTelemetryComponent.h - Read-only vehicle movement data.
// Location: Source/ApexDrive/Vehicles/ADVehicleTelemetryComponent.h
//
// Step 5 extension: local acceleration (G), ground surface classification
// (via FWheelStatus.PhysMaterial), frame time, and an aggregate snapshot
// (FADVehicleTelemetrySnapshot) so tools/HUD read one struct instead of
// chasing five components.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "World/ADSurfaceTypes.h"
#include "ADVehicleTelemetryComponent.generated.h"

class AADVehicle;
class UADVehicleHandlingComponent;

/**
 * FADVehicleTelemetrySnapshot - one-frame aggregate of vehicle state.
 * Pure data; built by UADVehicleTelemetryComponent::GetSnapshot().
 */
USTRUCT(BlueprintType)
struct FADVehicleTelemetrySnapshot
{
	GENERATED_BODY()

	/** Ground speed in km/h. */
	UPROPERTY(BlueprintReadOnly, Category = "Vehicle|Telemetry")
	float SpeedKMH = 0.0f;

	/** Signed forward speed in km/h (negative when reversing). */
	UPROPERTY(BlueprintReadOnly, Category = "Vehicle|Telemetry")
	float ForwardSpeedKMH = 0.0f;

	/** Engine speed in RPM (0 when the Chaos setup is invalid). */
	UPROPERTY(BlueprintReadOnly, Category = "Vehicle|Telemetry")
	float EngineRPM = 0.0f;

	/** Commanded Chaos gear (-1 reverse, 0 neutral, 1+ forward). */
	UPROPERTY(BlueprintReadOnly, Category = "Vehicle|Telemetry")
	int32 Gear = 0;

	/** Driver throttle 0..1 (raw input). */
	UPROPERTY(BlueprintReadOnly, Category = "Vehicle|Telemetry")
	float Throttle = 0.0f;

	/** Driver brake 0..1 (raw input). */
	UPROPERTY(BlueprintReadOnly, Category = "Vehicle|Telemetry")
	float Brake = 0.0f;

	/** Driver steering -1..1 (raw input). */
	UPROPERTY(BlueprintReadOnly, Category = "Vehicle|Telemetry")
	float Steering = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Vehicle|Telemetry")
	bool bHandbrake = false;

	/** Smoothed longitudinal acceleration in G (+ = accelerating, - = braking). */
	UPROPERTY(BlueprintReadOnly, Category = "Vehicle|Telemetry")
	float LongitudinalG = 0.0f;

	/** Smoothed lateral acceleration in G (+ = accelerating to the right). */
	UPROPERTY(BlueprintReadOnly, Category = "Vehicle|Telemetry")
	float LateralG = 0.0f;

	/** Classified ground surface (majority of contacting wheels). */
	UPROPERTY(BlueprintReadOnly, Category = "Vehicle|Telemetry")
	EADSurfaceType GroundSurface = EADSurfaceType::Unknown;

	/** Max driven-wheel slip this frame (0..1). */
	UPROPERTY(BlueprintReadOnly, Category = "Vehicle|Telemetry")
	float MaxDrivenWheelSlip = 0.0f;

	/** Max wheel skid this frame (0..1). */
	UPROPERTY(BlueprintReadOnly, Category = "Vehicle|Telemetry")
	float MaxWheelSkid = 0.0f;

	/** True when at least one wheel touches ground. */
	UPROPERTY(BlueprintReadOnly, Category = "Vehicle|Telemetry")
	bool bAnyWheelInContact = false;

	/** Traction-control intervention last frame (0..1). */
	UPROPERTY(BlueprintReadOnly, Category = "Vehicle|Telemetry")
	float TractionControlIntervention = 0.0f;

	/** ABS intervention last frame (0..1). */
	UPROPERTY(BlueprintReadOnly, Category = "Vehicle|Telemetry")
	float ABSIntervention = 0.0f;

	/** Stability-assist intervention last frame (0..1). */
	UPROPERTY(BlueprintReadOnly, Category = "Vehicle|Telemetry")
	float StabilityIntervention = 0.0f;

	/** Frame time of the last telemetry update in milliseconds. */
	UPROPERTY(BlueprintReadOnly, Category = "Vehicle|Telemetry")
	float FrameTimeMs = 0.0f;
};

/**
 * UADVehicleTelemetryComponent
 *
 * Reads movement data from its AADVehicle owner and exposes it for any
 * consumer (UI, audio, camera, debug tools). Strictly read-only: it never
 * controls the vehicle.
 *
 * Units: Unreal native (cm/s) internally; KMH/G getters convert for display.
 */
UCLASS(ClassGroup = (ApexDrive), meta = (BlueprintSpawnableComponent))
class UADVehicleTelemetryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UADVehicleTelemetryComponent();

	//~ UActorComponent interface
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Ground speed magnitude in km/h. */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Vehicle|Telemetry")
	float GetSpeedKMH() const;

	/** Signed forward speed in km/h (negative when reversing). */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Vehicle|Telemetry")
	float GetForwardSpeedKMH() const;

	/** World-space velocity in cm/s. */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Vehicle|Telemetry")
	FVector GetCurrentVelocity() const { return Velocity; }

	/** Smoothed world-space acceleration in cm/s^2. */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Vehicle|Telemetry")
	FVector GetCurrentAcceleration() const { return Acceleration; }

	/** Smoothed longitudinal acceleration in G (vehicle-local +X). */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Vehicle|Telemetry")
	float GetLongitudinalG() const { return LongitudinalG; }

	/** Smoothed lateral acceleration in G (vehicle-local +Y). */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Vehicle|Telemetry")
	float GetLateralG() const { return LateralG; }

	/** Surface under the majority of contacting wheels. */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Vehicle|Telemetry")
	EADSurfaceType GetGroundSurface() const { return GroundSurface; }

	/** Frame time of the last update in ms (for on-HUD performance readouts). */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Vehicle|Telemetry")
	float GetFrameTimeMs() const { return FrameTimeMs; }

	/** True while speed exceeds the movement threshold. */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Vehicle|Telemetry")
	bool IsMoving() const { return bIsMoving; }

	/** Aggregates everything (own state + pawn + assists) into one struct. */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Vehicle|Telemetry")
	FADVehicleTelemetrySnapshot GetSnapshot() const;

	/** Speed threshold (cm/s) under which the vehicle counts as not moving. */
	UPROPERTY(EditAnywhere, Category = "ApexDrive|Vehicle|Telemetry", meta = (ClampMin = "0.0"))
	float MovingThreshold = 10.0f;

protected:
	//~ UActorComponent interface
	virtual void BeginPlay() override;

private:
	/** Smoothing factor for acceleration reporting (higher = twitchier). */
	UPROPERTY(EditAnywhere, Category = "ApexDrive|Vehicle|Telemetry", meta = (ClampMin = "0.1", ClampMax = "60.0"))
	float AccelerationSmoothing = 8.0f;

	TWeakObjectPtr<AADVehicle> OwnerVehicle = nullptr;

	FVector Velocity = FVector::ZeroVector;
	FVector Acceleration = FVector::ZeroVector;

	float LongitudinalG = 0.0f;
	float LateralG = 0.0f;
	EADSurfaceType GroundSurface = EADSurfaceType::Unknown;
	float FrameTimeMs = 0.0f;

	bool bIsMoving = false;
};
