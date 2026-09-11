// ADTrafficControllable.h - Core-owned traffic-agent contract.
// Location: Source/ApexDrive/Core/ADTrafficControllable.h
//
// The ONLY vehicle-facing surface the traffic system is allowed to use.
// Core owns this interface (ProjectArchitecture §1: Core never includes
// system folders; system folders may include Core). AADVehicle implements
// it in the Vehicles system without knowing Traffic exists - mirroring how
// AADVehicle already consumes input through FADVehicleInputState (its
// documented AI/test entry point).
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "ADTrafficControllable.generated.h"

/** Movement command handed to a controllable vehicle for one update. Pure data. */
USTRUCT(BlueprintType)
struct FADTrafficCommand
{
	GENERATED_BODY()

	/** 0..1 commanded throttle. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Traffic")
	float Throttle = 0.0f;

	/** 0..1 commanded brake. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Traffic")
	float Brake = 0.0f;

	/** -1..1 commanded steering (left negative, right positive). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Traffic")
	float Steering = 0.0f;

	/** True to hold the handbrake (traffic uses it to park at standstill). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Traffic")
	bool bHandbrake = false;

	/** Clamps every member to its valid range. */
	void ClampToValidRange()
	{
		Throttle  = FMath::Clamp(Throttle,  0.0f, 1.0f);
		Brake     = FMath::Clamp(Brake,     0.0f, 1.0f);
		Steering  = FMath::Clamp(Steering, -1.0f, 1.0f);
	}
};

/**
 * IADTrafficControllable
 *
 * Contract for anything the traffic system can command. Implemented by
 * AADVehicle; future traffic-specific pawns may implement it as well.
 *
 * Implementations must keep the command active until changed - the traffic
 * controller updates it on its own schedule, not necessarily every frame.
 */
UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UADTrafficControllable : public UInterface
{
	GENERATED_BODY()
};

class APEXDRIVE_API IADTrafficControllable
{
	GENERATED_BODY()

public:
	/** Applies a clamped movement command (the traffic controller's output). */
	virtual void TrafficApplyCommand(const FADTrafficCommand& Command) = 0;

	/** Signed forward speed in cm/s (negative when reversing). */
	virtual float TrafficGetForwardSpeedCMs() const = 0;

	/** Ground speed magnitude in cm/s. */
	virtual float TrafficGetSpeedCMs() const = 0;

	/** World-space velocity in cm/s. */
	virtual FVector TrafficGetVelocity() const = 0;

	/** True when this vehicle is commanded by the local player (not traffic). */
	virtual bool TrafficIsPlayerControlled() const = 0;

	/** Frozen/stationary agent this frame (parked, wrecked or a standstill hold). */
	virtual bool TrafficIsStaticObstacle() const = 0;

	/** World-space 2D bounds radius in cm (body half-length diagonal estimate). */
	virtual float TrafficGetBoundingRadiusCM() const = 0;

	/** Called by the traffic manager right after spawning a traffic vehicle. */
	virtual void TrafficOnSpawnedAsTraffic() = 0;

	/**
	 * Recovery: place the vehicle upright on its lane transform with motion
	 * and input fully zeroed. Used for stuck/collision recovery. Must report
	 * TrafficIsRecovering() == true for a short grace period afterwards.
	 */
	virtual void TrafficResetToLane(const FTransform& LaneTransform) = 0;

	/** True during the grace window after TrafficResetToLane. */
	virtual bool TrafficIsRecovering() const = 0;
};
