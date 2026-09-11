// ADWeatherSystem.h - Preset blending, auto-changes, wetness, lightning.
// Location: Source/ApexDrive/Atmosphere/ADWeatherSystem.h
//
// Owns current/target presets, 0..1 transition blending, dynamic auto-change
// timer, wetness integration and the lightning clock. World-free (Update
// takes deltas); effects application stays in the atmosphere manager.
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Atmosphere/ADAtmosphereTypes.h"
#include "ADWeatherSystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FADWeatherChanged, EADWeatherType, NewWeather, EADWeatherType, OldWeather);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FADLightningStrike);

/**
 * UADWeatherSystem - modular data-driven weather state.
 */
UCLASS()
class UADWeatherSystem : public UObject
{
	GENERATED_BODY()

public:
	void Initialize(const TArray<FADWeatherPreset>& InPresets, float InTransitionSeconds,
		bool bInDynamicWeather, float InChangeMinSeconds, float InChangeMaxSeconds,
		float InWetRate, float InDryRate);

	/** Requests a preset (restarts the blend); false when unknown. */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Atmosphere")
	bool SetWeather(EADWeatherType Type);

	/** Advances blending, auto-changes, wetness and lightning. */
	void Update(float DeltaSeconds);

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Atmosphere")
	EADWeatherType GetWeather() const { return Current.Type; }

	/** Blended live parameters (what effects consume). */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Atmosphere")
	FADWeatherPreset GetBlended() const { return Blended; }

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Atmosphere")
	float GetTransitionProgress01() const { return TransitionProgress01; }

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Atmosphere")
	float GetWetness() const { return Wetness; }

	UPROPERTY(BlueprintAssignable, Category = "ApexDrive|Atmosphere")
	FADWeatherChanged OnWeatherChanged;

	UPROPERTY(BlueprintAssignable, Category = "ApexDrive|Atmosphere")
	FADLightningStrike OnLightningStrike;

private:
	/** Picks a different preset uniformly (round-robin offset, no weights this step). */
	void AutoChangeWeather();

	static FADWeatherPreset BlendPresets(const FADWeatherPreset& A, const FADWeatherPreset& B, float Alpha);

	TArray<FADWeatherPreset> Presets;
	FADWeatherPreset Current;
	FADWeatherPreset Target;
	FADWeatherPreset Blended;

	float TransitionSeconds = 8.0f;
	float TransitionProgress01 = 1.0f;

	bool bDynamicWeather = true;
	float ChangeMinSeconds = 90.0f;
	float ChangeMaxSeconds = 240.0f;
	float TimeToAutoChange = 0.0f;
	int32 AutoChangeOffset = 0;

	float WetRatePerSecond = 0.05f;
	float DryRatePerSecond = 0.01f;
	float Wetness = 0.0f;

	float TimeToLightning = -1.0f;
};
