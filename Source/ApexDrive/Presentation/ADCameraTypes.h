// ADCameraTypes.h - Shared camera enums and small types.
// Location: Source/ApexDrive/Presentation/ADCameraTypes.h
#pragma once

#include "CoreMinimal.h"
#include "ADCameraTypes.generated.h"

/** Vehicle camera modes cycled with the camera action (V / Right Shoulder). */
UENUM(BlueprintType)
enum class EADVehicleCameraMode : uint8
{
	ThirdPerson,
	CloseChase,
	Hood,
	Bumper,
	FirstPerson
};

/**
 * FADLookOrbitState - driver look-orbit camera state (Step 5).
 *
 * Consumed by UADVehicleCameraComponent; orbits chase cameras around the
 * vehicle while the look action (mouse / right stick) is held, then blends
 * back to the automatic velocity-following camera. Pure data + decay.
 */
USTRUCT(BlueprintType)
struct FADLookOrbitState
{
	GENERATED_BODY()

	/** Current orbit yaw offset (deg) from the automatic chase direction. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Camera")
	float OrbitYaw = 0.0f;

	/** Current orbit pitch offset (deg), positive = look up. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Camera")
	float OrbitPitch = 0.0f;

	/** Seconds since the last look input (drives the auto-return hold/blend). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Camera")
	float SecondsSinceInput = 0.0f;

	/** True while the look action is producing input this frame. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Camera")
	bool bLookHeld = false;

	/** True when the offsets are fully blended back to the follow camera. */
	bool IsReturningToFollow() const
	{
		return !bLookHeld && FMath::IsNearlyZero(OrbitYaw) && FMath::IsNearlyZero(OrbitPitch);
	}

	/** Zeros the offsets (used by camera snap on vehicle reset). */
	void Reset()
	{
		OrbitYaw = 0.0f;
		OrbitPitch = 0.0f;
		SecondsSinceInput = 0.0f;
		bLookHeld = false;
	}
};

/** Fired when the camera mode changed (mode cycle or settings restore). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FADVehicleCameraModeChanged, EADVehicleCameraMode, NewMode);
