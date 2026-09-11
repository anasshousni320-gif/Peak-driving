// ADVehicleFeedbackComponent.h - Controller vibration & motion feedback hub.
// Location: Source/ApexDrive/Presentation/ADVehicleFeedbackComponent.h
//
// Vibration uses the verified UE 5.3 asset-based path:
// APlayerController::ClientPlayForceFeedback(UForceFeedbackEffect*, Intensity,
// bLooping, Tag) + ClientStopForceFeedback. Effects are editor-created assets
// (see Documentation/Presentation/FeedbackSetup.md); per-event intensity
// scaling gives us engine/slip/brake loops and gear/collision/landing pulses
// without any platform-specific motor code. Raw per-motor control would be a
// platform extension and is deliberately out of scope.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ADVehicleFeedbackDataAsset.h"
#include "ADVehicleFeedbackComponent.generated.h"

class APlayerController;
class UADVehicleTelemetryComponent;
class UForceFeedbackEffect;
class UForceFeedbackAttenuation;

/**
 * UADVehicleFeedbackComponent
 *
 * Controller vibration via the verified UE 5.3 asset-based API
 * (APlayerController::ClientPlayForceFeedback with a UForceFeedbackEffect
 * asset + attenuation), plus intensity reporting for the debug display.
 * Continuous effects are refired while active; one-shots have cooldowns.
 * Global accessibility gate: UADDeveloperSettings::bEnableControllerVibration.
 */
UCLASS(ClassGroup = (ApexDrive), meta = (BlueprintSpawnableComponent))
class UADVehicleFeedbackComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UADVehicleFeedbackComponent();

	//~ UActorComponent interface
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Vibration profile asset. Assigned in the vehicle Blueprint. */
	UPROPERTY(EditDefaultsOnly, Category = "ApexDrive|Feedback")
	TObjectPtr<UADVehicleFeedbackDataAsset> FeedbackData = nullptr;

	/** Force feedback asset for engine/slip/brake loops (editor-created). */
	UPROPERTY(EditDefaultsOnly, Category = "ApexDrive|Feedback")
	TObjectPtr<UForceFeedbackEffect> ContinuousEffect = nullptr;

	/** Force feedback asset for gear/collision/landing pulses (editor-created). */
	UPROPERTY(EditDefaultsOnly, Category = "ApexDrive|Feedback")
	TObjectPtr<UForceFeedbackEffect> PulseEffect = nullptr;

	/** Optional attenuation (play radius/mixing). */
	UPROPERTY(EditDefaultsOnly, Category = "ApexDrive|Feedback")
	TObjectPtr<UForceFeedbackAttenuation> Attenuation = nullptr;

	/** Called by AADVehicle (BeginPlay). */
	void Configure(UADVehicleTelemetryComponent* InTelemetry);

	//~ Events (called by pawn/audio relays) --------------------------------------
	void OnGearShift();
	void OnImpact(float ImpactStrength);
	void OnLanding(float DownwardSpeed);

	//~ Debug intensities (0..1) -----------------------------------------------------
	float GetEngineVibrationIntensity() const { return EngineVibrationIntensity; }
	float GetSlipVibrationIntensity() const { return SlipVibrationIntensity; }
	float GetBrakeVibrationIntensity() const { return BrakeVibrationIntensity; }

protected:
	virtual void BeginPlay() override;

private:
	/** Plays the pulse effect at a 0..1 scale (gated by accessibility + data). */
	void PlayPulse(float Scale);

	/** Refires the continuous effect at the given scale if not already playing. */
	void PlayContinuous(float Scale);

	UPROPERTY()
	TObjectPtr<UADVehicleTelemetryComponent> Telemetry = nullptr;

	// Continuous intensities (smoothed).
	float EngineVibrationIntensity = 0.0f;
	float SlipVibrationIntensity = 0.0f;
	float BrakeVibrationIntensity = 0.0f;
	float CurrentContinuousScale = 0.0f;

	// Landing detection.
	bool bWasAirborne = false;
	float LastAirborneDownSpeed = 0.0f;

	// Pulse cooldowns.
	float GearPulseCooldown = 0.0f;
	float LandingPulseCooldown = 0.0f;
	float CollisionPulseCooldown = 0.0f;

	bool bContinuousActive = false;
	bool bConfigured = false;
};
