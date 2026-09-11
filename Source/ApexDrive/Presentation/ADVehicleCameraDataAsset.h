// ADVehicleCameraDataAsset.h - Per-vehicle camera tuning.
// Location: Source/ApexDrive/Presentation/ADVehicleCameraDataAsset.h
//
// All camera values live here - no camera numbers are hardcoded in C++.
// One asset per vehicle feel (DA_Camera_*), assigned on the vehicle's
// UADVehicleCameraComponent in the vehicle Blueprint.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ADCameraTypes.h"
#include "ADVehicleCameraDataAsset.generated.h"

/**
 * UADVehicleCameraDataAsset - camera profiles per vehicle.
 */
UCLASS(BlueprintType)
class UADVehicleCameraDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	//~ Chase framing (ThirdPerson / CloseChase) --------------------------------
	/** Third-person arm length (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Framing", meta = (ClampMin = "50.0"))
	float CameraDistance = 650.0f;

	/** CloseChase arm length (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Framing", meta = (ClampMin = "50.0"))
	float CloseChaseDistance = 400.0f;

	/** Chase camera height above the vehicle origin (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Framing", meta = (ClampMin = "0.0"))
	float CameraHeight = 220.0f;

	/** Chase camera lateral offset (cm; positive = right). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Framing")
	float CameraSideOffset = 0.0f;

	/** Look-at height above the vehicle origin (cm) - aims the chase pitch. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Framing", meta = (ClampMin = "0.0"))
	float LookAtHeight = 90.0f;

	/** Shortest arm length the collision/recovery system may settle at (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Framing", meta = (ClampMin = "30.0"))
	float MinCameraDistance = 180.0f;

	//~ Field of view -------------------------------------------------------------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|FOV", meta = (ClampMin = "30.0", ClampMax = "120.0"))
	float BaseFOV = 75.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|FOV", meta = (ClampMin = "30.0", ClampMax = "140.0"))
	float MaxFOV = 95.0f;

	/** Speed (km/h) at which FOV reaches MaxFOV. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|FOV", meta = (ClampMin = "10.0"))
	float FOVSpeedKMH = 180.0f;

	//~ Lag & look-ahead ------------------------------------------------------------
	/** Position lag speed (spring arm CameraLagSpeed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Lag", meta = (ClampMin = "1.0"))
	float PositionLagSpeed = 18.0f;

	/** Rotation lag speed (spring arm CameraRotationLagSpeed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Lag", meta = (ClampMin = "1.0"))
	float RotationLagSpeed = 12.0f;

	/** Base look-ahead distance along the vehicle's velocity (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|LookAhead", meta = (ClampMin = "0.0"))
	float LookAheadDistance = 120.0f;

	/** Maximum look-ahead offset magnitude (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|LookAhead", meta = (ClampMin = "0.0"))
	float MaxLookAhead = 300.0f;

	//~ Look orbit (driver look input while driving) -------------------------------
	/** Horizontal orbit rate (deg/s) at full look-axis deflection. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Look", meta = (ClampMin = "10.0", ClampMax = "720.0"))
	float LookYawRate = 180.0f;

	/** Vertical orbit rate (deg/s) at full look-axis deflection. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Look", meta = (ClampMin = "10.0", ClampMax = "360.0"))
	float LookPitchRate = 90.0f;

	/** Orbit yaw clamp (deg) each side of the automatic chase direction. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Look", meta = (ClampMin = "0.0", ClampMax = "180.0"))
	float MaxOrbitYaw = 90.0f;

	/** Orbit pitch clamp (deg; + = camera looks up). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Look", meta = (ClampMin = "0.0", ClampMax = "60.0"))
	float MaxOrbitPitch = 25.0f;

	/** Seconds the orbit holds after the last look input before blending back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Look", meta = (ClampMin = "0.0", ClampMax = "10.0"))
	float LookReturnDelay = 0.75f;

	/** Return blend speed (FInterpTo rate) toward the follow camera. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Look", meta = (ClampMin = "0.1", ClampMax = "20.0"))
	float LookReturnSpeed = 4.0f;

	/** Free look while driving: accessibility + gameplay kill switch (0 disables). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Look", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float LookOrbitStrength = 1.0f;

	//~ Motion feedback (tilts, shake) ----------------------------------------------
	/** Roll degrees at full steering (signed; applied as camera tilt). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Tilt", meta = (ClampMin = "0.0", ClampMax = "10.0"))
	float SteeringCameraTilt = 2.5f;

	/** Pitch degrees at full acceleration (nose-up feel). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Tilt", meta = (ClampMin = "0.0", ClampMax = "10.0"))
	float AccelerationCameraTilt = 1.5f;

	/** Pitch degrees at full braking (nose-down feel). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Tilt", meta = (ClampMin = "0.0", ClampMax = "10.0"))
	float BrakingCameraTilt = 2.5f;

	/** Shake amplitude (cm) at high speed. 0 disables. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Shake", meta = (ClampMin = "0.0", ClampMax = "5.0"))
	float HighSpeedShakeStrength = 0.8f;

	/** Speed (km/h) where high-speed shake starts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Shake", meta = (ClampMin = "10.0"))
	float HighSpeedShakeThresholdKMH = 120.0f;

	/** Shake amplitude (cm) for collisions, scaled by impact strength. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Shake", meta = (ClampMin = "0.0", ClampMax = "15.0"))
	float CollisionShakeStrength = 4.0f;

	//~ Mode transitions & fixed modes -------------------------------------------------
	/** Seconds for a smooth mode transition (approximate; implemented as blend rate). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Transition", meta = (ClampMin = "0.05", ClampMax = "3.0"))
	float TransitionDuration = 0.4f;

	/** First-person camera offset from the vehicle origin (placeholder interior). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Interior")
	FVector FirstPersonInteriorOffset = FVector(30.0f, 0.0f, 120.0f);

	/** Hood camera offset from the vehicle origin. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Interior")
	FVector HoodCameraOffset = FVector(80.0f, 0.0f, 110.0f);

	/** Bumper camera offset from the vehicle origin. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Interior")
	FVector BumperCameraOffset = FVector(180.0f, 0.0f, 45.0f);
};
