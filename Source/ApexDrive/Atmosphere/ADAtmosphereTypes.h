// ADAtmosphereTypes.h - Shared atmosphere value types.
// Location: Source/ApexDrive/Atmosphere/ADAtmosphereTypes.h
//
// Pure data + tiny pure helpers; CoreMinimal only. Never includes Vehicles/,
// Traffic/, Missions/, Police/, Progression/ or UI/ headers.
#pragma once

#include "CoreMinimal.h"
#include "ADAtmosphereTypes.generated.h"

/** Weather kinds (data selects behavior; no per-type classes). */
UENUM(BlueprintType)
enum class EADWeatherType : uint8
{
	Clear,
	Cloudy,
	Rain,
	HeavyRain,
	Storm,
	Fog
};

/** Pedestrian behavior states (telemetry + debug). */
UENUM(BlueprintType)
enum class EADPedestrianState : uint8
{
	Idle,
	Walking,
	Crossing
};

/** One data-driven weather preset (all intensities 0..1 unless noted). */
USTRUCT(BlueprintType)
struct FADWeatherPreset
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere")
	EADWeatherType Type = EADWeatherType::Clear;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CloudCoverage = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float RainIntensity = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FogDensity = 0.0f;

	/** Wind speed in cm/s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere", meta = (ClampMin = "0.0"))
	float WindSpeedCMs = 200.0f;

	/** Lightning strikes per minute (Storm only; 0 = none). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere", meta = (ClampMin = "0.0"))
	float LightningPerMinute = 0.0f;

	/** Target road wetness while active (0..1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float WetnessTarget = 0.0f;

	/** Ambient-light multiplier while active. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float AmbientDimming = 1.0f;
};

/** One data-driven pedestrian type. */
USTRUCT(BlueprintType)
struct FADPedestrianType
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere")
	FName TypeID = NAME_None;

	/** Walk speed in cm/s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere", meta = (ClampMin = "10.0"))
	float WalkSpeedCMs = 140.0f;

	/** Relative spawn weight (0 disables the entry). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere", meta = (ClampMin = "0.0"))
	float RelativeWeight = 1.0f;

	/** Pedestrian pawn class (BP child of AADPedestrian). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere")
	TSubclassOf<AActor> PawnClass = nullptr;
};

/** Density policy computed by the density manager (plain data). */
USTRUCT(BlueprintType)
struct FADDensityPolicy
{
	GENERATED_BODY()

	/** Pedestrian target count. */
	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Atmosphere")
	int32 PedestrianTarget = 0;

	/** Traffic level: 0 = Low, 1 = Medium, 2 = High (bridge maps the enum). */
	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Atmosphere")
	int32 TrafficLevel = 1;

	/** Ambience selector (Day/Night/Rain/Storm/Fog/Cloudy). */
	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Atmosphere")
	FName AmbienceTag = TEXT("Day");
};

/** UI/debug-facing atmosphere snapshot (no logic, no refs). */
USTRUCT(BlueprintType)
struct FADAtmosphereTelemetry
{
	GENERATED_BODY()

	/** Hours 0..24. */
	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Atmosphere")
	float TimeHours = 12.0f;

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Atmosphere")
	bool bIsNight = false;

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Atmosphere")
	EADWeatherType Weather = EADWeatherType::Clear;

	/** 0..1 blend from current toward target preset. */
	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Atmosphere")
	float TransitionProgress01 = 1.0f;

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Atmosphere")
	float RainIntensity = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Atmosphere")
	float Wetness = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Atmosphere")
	int32 PedestrianCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Atmosphere")
	int32 PedestrianTarget = 0;

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Atmosphere")
	FName AmbienceTag = TEXT("Day");
};

/** Sun position helpers (pure; automation-tested). */
inline float ADSunElevationDegrees(float TimeHours)
{
	// Sunrise 6h, sunset 18h; +90 at noon, negative at night.
	const float Wrapped = FMath::Fmod(TimeHours, 24.0f);
	return 90.0f * FMath::Sin(PI * (Wrapped - 6.0f) / 12.0f);
}

inline float ADSunAzimuthDegrees(float TimeHours)
{
	const float Wrapped = FMath::Fmod(TimeHours, 24.0f);
	return FMath::Fmod((Wrapped - 6.0f) / 12.0f * 180.0f + 360.0f, 360.0f);
}

/** 0 = full day, 1 = full night (smooth around the horizon). */
inline float ADNightFactor(float ElevationDegrees)
{
	return FMath::Clamp(-ElevationDegrees / 12.0f, 0.0f, 1.0f);
}
