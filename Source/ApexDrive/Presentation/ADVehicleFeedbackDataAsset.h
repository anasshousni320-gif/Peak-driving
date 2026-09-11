// ADVehicleFeedbackDataAsset.h - Motion/controller feedback tuning.
// Location: Source/ApexDrive/Presentation/ADVehicleFeedbackDataAsset.h
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ADVehicleFeedbackDataAsset.generated.h"

/**
 * UADVehicleFeedbackDataAsset - vibration/feedback tuning with hard maxima.
 * Strengths are 0..1 device output; anything beyond that would be clipped by
 * the hardware anyway, and the component clamps regardless.
 */
UCLASS(BlueprintType)
class UADVehicleFeedbackDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	//~ Engine rumble (speed/RPM based idle vibration) ---------------------------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Feedback|Engine", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float EngineVibrationMax = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Feedback|Engine", meta = (ClampMin = "0.1", ClampMax = "60.0"))
	float EngineVibrationFrequency = 18.0f;

	//~ Events -------------------------------------------------------------------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Feedback|Events", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float GearShiftStrength = 0.4f;

	/** Seconds a gear-shift pulse lasts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Feedback|Events", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float GearShiftDuration = 0.12f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Feedback|Events", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CollisionStrengthMax = 0.8f;

	/** Collision impulse (kg*cm/s) that maps to full CollisionStrengthMax. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Feedback|Events", meta = (ClampMin = "1.0"))
	float CollisionImpulseFullScale = 300000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Feedback|Events", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float TireSlipStrength = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Feedback|Events", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BrakingStrength = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Feedback|Events", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float LandingStrength = 0.5f;

	/** Downward velocity (cm/s) at/above which a landing is registered. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Feedback|Events", meta = (ClampMin = "100.0"))
	float LandingVelocityThreshold = 700.0f;

	//~ Limits & smoothing --------------------------------------------------------
	/** Absolute cap for combined continuous vibration (accessibility + hardware). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Feedback|Limits", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MaxContinuousVibration = 0.5f;

	/** Interpolation speed for continuous vibration changes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Feedback|Limits", meta = (ClampMin = "1.0", ClampMax = "60.0"))
	float VibrationSmoothing = 10.0f;
};
