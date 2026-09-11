// ADAtmosphereConfigDataAsset.h - Data-driven atmosphere configuration.
// Location: Source/ApexDrive/Atmosphere/ADAtmosphereConfigDataAsset.h
//
// One asset (DA_Atmosphere_*) feeds time, weather, pedestrians, ambience and
// density. No atmosphere constants in C++ (CodingStandards 5).
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Atmosphere/ADAtmosphereTypes.h"
#include "ADAtmosphereConfigDataAsset.generated.h"

class USoundBase;

/**
 * UADAtmosphereConfigDataAsset - all Step 11 tuning in one data asset.
 * Config only; C++ consumes, never writes.
 */
UCLASS(BlueprintType)
class UADAtmosphereConfigDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	//~ Time ---------------------------------------------------------------------------------
	/** Game hours advanced per real second (0 = frozen). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere|Time", meta = (ClampMin = "0.0"))
	float HoursPerSecond = 0.008f;

	/** Clock start (hours 0..24). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere|Time", meta = (ClampMin = "0.0", ClampMax = "24.0"))
	float StartHour = 9.0f;

	/** Day sun intensity (lux-ish, directional light). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere|Time", meta = (ClampMin = "0.0"))
	float DaySunIntensity = 3.0f;

	/** Night (moon) intensity floor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere|Time", meta = (ClampMin = "0.0"))
	float NightSunIntensity = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere|Time")
	FColor DaySunColor = FColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere|Time")
	FColor NightSunColor = FColor(120, 140, 200);

	/** Skylight intensity day/night. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere|Time", meta = (ClampMin = "0.0"))
	float DaySkyIntensity = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere|Time", meta = (ClampMin = "0.0"))
	float NightSkyIntensity = 0.15f;

	//~ Weather -----------------------------------------------------------------------------------
	/** Preset catalogue (first entry = default weather). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere|Weather")
	TArray<FADWeatherPreset> WeatherPresets;

	/** Seconds for a full preset blend. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere|Weather", meta = (ClampMin = "1.0"))
	float WeatherTransitionSeconds = 8.0f;

	/** Automatic weather changes (off = designer/debug driven). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere|Weather")
	bool bDynamicWeather = true;

	/** Random interval band between auto changes (seconds). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere|Weather", meta = (ClampMin = "5.0"))
	float WeatherChangeMinSeconds = 90.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere|Weather", meta = (ClampMin = "5.0"))
	float WeatherChangeMaxSeconds = 240.0f;

	/** Wetness rates per second (wetten toward target / dry toward 0). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere|Weather", meta = (ClampMin = "0.0"))
	float WetRatePerSecond = 0.05f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere|Weather", meta = (ClampMin = "0.0"))
	float DryRatePerSecond = 0.01f;

	/** Rain effect actor (BP with Niagara implementing IADWeatherDriven; null = none). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere|Weather")
	TSubclassOf<AActor> RainVFXActorClass = nullptr;

	/** Thunder one-shot (null = silent lightning). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere|Weather")
	TObjectPtr<USoundBase> ThunderSound = nullptr;

	//~ Pedestrians --------------------------------------------------------------------------------------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere|Pedestrians")
	TArray<FADPedestrianType> PedestrianTypes;

	/** Daytime population target. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere|Pedestrians", meta = (ClampMin = "0"))
	int32 BasePedestrianCount = 12;

	/** Hard cap regardless of density. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere|Pedestrians", meta = (ClampMin = "1"))
	int32 MaxPedestrians = 30;

	/** Night population multiplier (0..1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere|Pedestrians", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float NightPedestrianFactor = 0.4f;

	/** Storm population multiplier (0..1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere|Pedestrians", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float StormPedestrianFactor = 0.2f;

	/** Spawn band around the player (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere|Pedestrians", meta = (ClampMin = "1000.0"))
	float PedSpawnMinCM = 3000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere|Pedestrians", meta = (ClampMin = "2000.0"))
	float PedSpawnMaxCM = 15000.0f;

	/** Despawn beyond this distance (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere|Pedestrians", meta = (ClampMin = "5000.0"))
	float PedDespawnCM = 30000.0f;

	/** Traffic level at night (0 Low, 1 Medium, 2 High). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere|Density", meta = (ClampMin = "0", ClampMax = "2"))
	int32 NightTrafficLevel = 0;

	/** Traffic level in storm (0 Low, 1 Medium, 2 High). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere|Density", meta = (ClampMin = "0", ClampMax = "2"))
	int32 StormTrafficLevel = 0;

	/** Default traffic level otherwise. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere|Density", meta = (ClampMin = "0", ClampMax = "2"))
	int32 DefaultTrafficLevel = 1;

	//~ Ambience audio ----------------------------------------------------------------------------------------
	/** State tag (Day/Night/Rain/Storm/Fog/Cloudy) to looping ambience. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere|Audio")
	TMap<FName, TObjectPtr<USoundBase>> AmbienceSounds;

	/** Crossfade seconds on ambience switch. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere|Audio", meta = (ClampMin = "0.5"))
	float AmbienceFadeSeconds = 2.0f;

	//~ Interface -----------------------------------------------------------------------------------------------------
	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	/** Data validation (no world needed; used by automation tests). */
	bool ValidateConfig(FString& OutError) const;

	/** Preset lookup (null when unknown). */
	const FADWeatherPreset* FindPreset(EADWeatherType Type) const;
};
