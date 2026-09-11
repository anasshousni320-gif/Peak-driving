// ADVehicleTypes.h - Shared vehicle enums and input state struct.
// Location: Source/ApexDrive/Vehicles/ADVehicleTypes.h
//
// Types header (enum + struct together) is the accepted exception to the
// one-class-per-file rule: both types are value types with no behavior
// beyond clamping, and every vehicle file includes them.
#pragma once

#include "CoreMinimal.h"
#include "ADVehicleTypes.generated.h"

/** Fired when the exit-vehicle action is pressed (bound to the exit input action). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FADVehicleExitAction);

/** Fired when the change-camera action is pressed (future camera system consumes this). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FADVehicleCameraAction);

/** Fired when the development reset action (R) is pressed. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FADVehicleResetAction);

/** Fired on look input (Triggered) and when the look axis releases (Completed,
 *  zero vector). Parameter: processed 2D look axis (dead zone + sensitivity). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FADVehicleLookInput, FVector2D, LookAxis);

/** Fired when the vehicle chassis hits something. ImpactStrength = impulse magnitude in kg*cm/s, roughly scaled 0..1+. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FADVehicleImpact, float, ImpactStrength);

/** Category of vehicle. Drives which Chaos configuration the data asset feeds later. */
UENUM(BlueprintType)
enum class EADVehicleType : uint8
{
	Sedan,
	Sports,
	Muscle,
	Truck,
	Motorcycle
};

/** Which wheels the engine drives. Feeds the Chaos differential setup (BP) and traction control wheel selection (C++). */
UENUM(BlueprintType)
enum class EADVehicleDriveType : uint8
{
	FrontWheelDrive,
	RearWheelDrive,
	AllWheelDrive
};

/** Transmission behavior. Automatic is implemented; Manual is declared for future gear-based input. */
UENUM(BlueprintType)
enum class EADTransmissionType : uint8
{
	Automatic,
	Manual
};

/**
 * FADVehicleInputState - driver input snapshot.
 *
 * Collected by UADVehicleInputComponent, consumed by AADVehicle (which
 * forwards it to the Chaos movement component) and later by AI drivers.
 * Pure data + clamping; no logic, no engine API.
 */
USTRUCT(BlueprintType)
struct FADVehicleInputState
{
	GENERATED_BODY()

	/** 0..1 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle|Input")
	float Throttle = 0.0f;

	/** 0..1 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle|Input")
	float Brake = 0.0f;

	/** -1..1 (left negative, right positive) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle|Input")
	float Steering = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle|Input")
	bool bHandbrake = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle|Input")
	bool bHorn = false;

	/** Camera look delta/axis. Consumed by the future camera system; ignored by physics. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle|Input")
	FVector2D LookInput = FVector2D::ZeroVector;

	/** Clamps every member to its valid range. Called after any external write. */
	void ClampToValidRange()
	{
		Throttle  = FMath::Clamp(Throttle,  0.0f, 1.0f);
		Brake     = FMath::Clamp(Brake,     0.0f, 1.0f);
		Steering  = FMath::Clamp(Steering, -1.0f, 1.0f);
		LookInput = FVector2D(FMath::Clamp(LookInput.X, -1.0f, 1.0f),
		                      FMath::Clamp(LookInput.Y, -1.0f, 1.0f));
	}

	/** Zeros everything. */
	void Reset()
	{
		*this = FADVehicleInputState();
	}
};
