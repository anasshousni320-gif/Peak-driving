// ADVehicleAudioDataAsset.h - Per-vehicle audio configuration.
// Location: Source/ApexDrive/Presentation/ADVehicleAudioDataAsset.h
//
// Slots accept placeholder SoundBase assets (see Documentation/Presentation/
// AudioSetup.md). Engine + wind are persistent UAudioComponents modulated by
// telemetry; the rest are one-shots via GameplayStatics (no per-frame spawns).
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ADVehicleAudioDataAsset.generated.h"

class USoundBase;

UCLASS(BlueprintType)
class UADVehicleAudioDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	//~ Persistent loops -------------------------------------------------------
	/** Engine loop: idle/accel/high-RPM layers are crossfaded inside one Sound Cue (doc: AudioSetup.md). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio|Loops")
	TObjectPtr<USoundBase> EngineLoop = nullptr;

	/** Wind/road loop, volume rises with speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio|Loops")
	TObjectPtr<USoundBase> WindLoop = nullptr;

	//~ One-shots ---------------------------------------------------------------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio|OneShots")
	TObjectPtr<USoundBase> TireSlipSound = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio|OneShots")
	TObjectPtr<USoundBase> BrakeSound = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio|OneShots")
	TObjectPtr<USoundBase> HandbrakeSound = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio|OneShots")
	TObjectPtr<USoundBase> GearShiftSound = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio|OneShots")
	TObjectPtr<USoundBase> CollisionSound = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio|OneShots")
	TObjectPtr<USoundBase> HornSound = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio|OneShots")
	TObjectPtr<USoundBase> ReverseSound = nullptr;

	//~ Tuning -------------------------------------------------------------------
	/** Engine pitch at idle RPM. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio|Tuning", meta = (ClampMin = "0.1", ClampMax = "2.0"))
	float EngineMinPitch = 0.7f;

	/** Engine pitch at MaxRPM. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio|Tuning", meta = (ClampMin = "0.1", ClampMax = "3.0"))
	float EngineMaxPitch = 1.7f;

	/** RPM that maps to EngineMaxPitch (usually the data asset's MaxRPM). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio|Tuning", meta = (ClampMin = "1000.0"))
	float EnginePitchMaxRPM = 7000.0f;

	/** Speed (km/h) at which the wind loop reaches full volume. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio|Tuning", meta = (ClampMin = "20.0"))
	float WindFullVolumeSpeedKMH = 140.0f;

	/** Slip magnitude (0..1) at which the slip one-shot can retrigger. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio|Tuning", meta = (ClampMin = "0.05", ClampMax = "1.0"))
	float SlipTriggerThreshold = 0.3f;

	/** Cooldown (s) for retriggerable one-shots (slip, gear). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio|Tuning", meta = (ClampMin = "0.0"))
	float OneShotCooldown = 0.5f;

	/** Master volume for all vehicle audio. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio|Tuning", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MasterVolume = 1.0f;
};
