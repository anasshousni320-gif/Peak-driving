// ADVehicleAudioComponent.h - Telemetry-driven vehicle audio.
// Location: Source/ApexDrive/Presentation/ADVehicleAudioComponent.h
//
// Responds to vehicle telemetry/input; implements no physics. Engine and wind
// are persistent UAudioComponents (created once, modulated in Tick). All
// other sounds are one-shots through UGameplayStatics::PlaySoundAtLocation
// with cooldowns - never spawn audio components per frame.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ADVehicleAudioDataAsset.h"
#include "ADVehicleAudioComponent.generated.h"

class UAudioComponent;
class UADVehicleTelemetryComponent;
class UADVehicleInputComponent;
class USoundBase;

/**
 * UADVehicleAudioComponent
 *
 * Reads vehicle telemetry + input state and drives engine/wind loops and
 * event one-shots. Placeholder assets are fine (see AudioSetup.md).
 */
UCLASS(ClassGroup = (ApexDrive), meta = (BlueprintSpawnableComponent))
class UADVehicleAudioComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UADVehicleAudioComponent();

	//~ UActorComponent interface
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Data asset with sound slots + tuning. Assigned in the vehicle Blueprint. */
	UPROPERTY(EditDefaultsOnly, Category = "ApexDrive|Audio")
	TObjectPtr<UADVehicleAudioDataAsset> AudioData = nullptr;

	/** Called by AADVehicle with its subsystems (BeginPlay). */
	void Configure(UADVehicleTelemetryComponent* InTelemetry, UADVehicleInputComponent* InInput);

	/** One-shot events (hooked to vehicle input/delegates). */
	void PlayGearShift() { PlayOneShot(AudioData ? AudioData->GearShiftSound : nullptr, GearShotCooldown); }
	void PlayHorn() { PlayOneShot(AudioData ? AudioData->HornSound : nullptr, HornShotCooldown); }
	void PlayHandbrake() { PlayOneShot(AudioData ? AudioData->HandbrakeSound : nullptr, GenericShotCooldown); }
	void PlayCollision(float ImpactStrength);

	/** Intensity values for debug (0..1 each). */
	float GetEngineIntensity() const { return EngineIntensity; }
	float GetSlipIntensity() const { return SlipIntensity; }
	float GetWindIntensity() const { return WindIntensity; }

protected:
	//~ UActorComponent interface
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Stops the persistent loops. */
	void StopLoops();

	/** Cooldown-guarded one-shot helper (no-op if asset null or on cooldown). */
	void PlayOneShot(USoundBase* Sound, float& CooldownRef);

	/** Current smoothed intensities (also used for debug display). */
	float EngineIntensity = 0.0f;
	float SlipIntensity = 0.0f;
	float WindIntensity = 0.0f;

	UPROPERTY()
	TObjectPtr<UAudioComponent> EngineLoopComponent = nullptr;

	UPROPERTY()
	TObjectPtr<UAudioComponent> WindLoopComponent = nullptr;

	UPROPERTY()
	TObjectPtr<UADVehicleTelemetryComponent> Telemetry = nullptr;

	UPROPERTY()
	TObjectPtr<UADVehicleInputComponent> Input = nullptr;

	// Cooldown timers (s remaining).
	float GearShotCooldown = 0.0f;
	float HornShotCooldown = 0.0f;
	float SlipShotCooldown = 0.0f;
	float BrakeShotCooldown = 0.0f;
	float GenericShotCooldown = 0.0f;

	/** Was the brake one-shot already fired for the current brake press? */
	bool bBrakeShotActive = false;

	/** Was the handbrake held last tick (rising-edge detection)? */
	bool bHandbrakeActive = false;

	/** Was the horn key held last tick (rising-edge detection)? */
	bool bHornActive = false;

	bool bConfigured = false;
};
