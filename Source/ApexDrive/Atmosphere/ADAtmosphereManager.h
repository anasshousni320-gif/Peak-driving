// ADAtmosphereManager.h - Time/weather application + ambience + effects.
// Location: Source/ApexDrive/Atmosphere/ADAtmosphereManager.h
//
// Owns UADTimeOfDay + UADWeatherSystem and applies them: sun/skylight/fog
// actors (designer-wired), rain VFX follower, lightning flashes + thunder,
// crossfading ambience loops. 0.25 s tick. Pedestrians/density live in their
// own managers; this class only publishes state.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Atmosphere/ADAtmosphereTypes.h"
#include "ADAtmosphereManager.generated.h"

class ADirectionalLight;
class ASkyLight;
class AExponentialHeightFog;
class UAudioComponent;
class USoundBase;
class UADAtmosphereConfigDataAsset;
class UADTimeOfDay;
class UADWeatherSystem;
class IADWeatherDriven;

/**
 * AADAtmosphereManager - applies time + weather to the level.
 * Light/fog actors are wired in the level (null-safe when absent).
 */
UCLASS()
class AADAtmosphereManager : public AActor
{
	GENERATED_BODY()

public:
	AADAtmosphereManager();

	//~ AActor interface
	virtual void Tick(float DeltaSeconds) override;

	/** Finds the level's manager (single instance expected). */
	static AADAtmosphereManager* Get(const UWorld* World);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere")
	TObjectPtr<UADAtmosphereConfigDataAsset> AtmosphereConfig = nullptr;

	/** Designer-wired sun (rotation/intensity/color driven). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere|Actors")
	TObjectPtr<ADirectionalLight> SunLight = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere|Actors")
	TObjectPtr<ASkyLight> SkyLight = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere|Actors")
	TObjectPtr<AExponentialHeightFog> FogActor = nullptr;

	//~ Control (designer/debug) ----------------------------------------------------------------
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Atmosphere")
	void SetTimeHours(float NewHours);

	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Atmosphere")
	bool SetWeather(EADWeatherType Type);

	//~ Queries (density/audio/debug read these) -----------------------------------------------
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Atmosphere")
	FADAtmosphereTelemetry GetTelemetry() const;

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Atmosphere")
	UADTimeOfDay* GetTimeOfDay() const { return TimeOfDay; }

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Atmosphere")
	UADWeatherSystem* GetWeatherSystem() const { return WeatherSystem; }

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Atmosphere")
	FName GetAmbienceTag() const { return AmbienceTag; }

	/** Step 12 quality lever: false destroys the rain actor and blocks respawn. */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Atmosphere")
	void SetRainVFXEnabled(bool bEnabled);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(EEndPlayReason::Type EndPlayReason) override;

private:
	//~ Application stages (one tick, in order) -------------------------------------------
	void ApplyLighting(float NightFactor, float WeatherDimming);
	void UpdateRainVFX(const FADWeatherPreset& Blended, float Wetness);
	void UpdateAmbience(float DeltaSeconds);
	void UpdateLightningFlash(float DeltaSeconds);

	/** Storm/Rain/Fog/Cloudy/Night/Day priority selector. */
	FName ResolveAmbienceTag(bool bIsNight, const FADWeatherPreset& Blended) const;

	/** Crossfades the loops toward the tag's sound (null-safe). */
	void SwitchAmbienceLoop(USoundBase* Sound);

	UFUNCTION()
	void HandleLightningStrike();

	UPROPERTY()
	TObjectPtr<UADTimeOfDay> TimeOfDay = nullptr;

	UPROPERTY()
	TObjectPtr<UADWeatherSystem> WeatherSystem = nullptr;

	/** Persistent loops for crossfading (created once, Presentation pattern). */
	UPROPERTY()
	TObjectPtr<UAudioComponent> AmbienceA = nullptr;

	UPROPERTY()
	TObjectPtr<UAudioComponent> AmbienceB = nullptr;

	bool bAmbienceFlip = false;
	FName AmbienceTag = TEXT("Day");
	FName ActiveLoopTag = NAME_None;

	/** Rain effect follower (designer BP class, Core interface only). */
	UPROPERTY()
	TObjectPtr<AActor> RainVFXActor = nullptr;

	IADWeatherDriven* RainDriven = nullptr;

	/** Lightning flash envelope (added to sun intensity, decays fast). */
	float LightningFlash = 0.0f;

	/** Rain effect kill switch (auto-quality; default on). */
	bool bRainVFXEnabled = true;
};
