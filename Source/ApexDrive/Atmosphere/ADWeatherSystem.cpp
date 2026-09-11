// ADWeatherSystem.cpp - Implementation of UADWeatherSystem.
// Location: Source/ApexDrive/Atmosphere/ADWeatherSystem.cpp
#include "Atmosphere/ADWeatherSystem.h"

#include "ApexDrive.h" // LogApexDrive

void UADWeatherSystem::Initialize(const TArray<FADWeatherPreset>& InPresets, float InTransitionSeconds,
	bool bInDynamicWeather, float InChangeMinSeconds, float InChangeMaxSeconds,
	float InWetRate, float InDryRate)
{
	Presets = InPresets;
	TransitionSeconds = FMath::Max(InTransitionSeconds, 0.5f);
	bDynamicWeather = bInDynamicWeather;
	ChangeMinSeconds = FMath::Max(InChangeMinSeconds, 1.0f);
	ChangeMaxSeconds = FMath::Max(ChangeMaxSeconds, ChangeMinSeconds);
	WetRatePerSecond = FMath::Max(InWetRate, 0.0f);
	DryRatePerSecond = FMath::Max(InDryRate, 0.0f);

	Current = Presets.Num() > 0 ? Presets[0] : FADWeatherPreset();
	Target = Current;
	Blended = Current;
	TransitionProgress01 = 1.0f;
	Wetness = 0.0f;
	TimeToAutoChange = FMath::RandRange(ChangeMinSeconds, ChangeMaxSeconds);
	TimeToLightning = -1.0f;
}

bool UADWeatherSystem::SetWeather(EADWeatherType Type)
{
	for (const FADWeatherPreset& Preset : Presets)
	{
		if (Preset.Type == Type && Target.Type != Type)
		{
			Target = Preset;
			TransitionProgress01 = 0.0f;
			TimeToAutoChange = FMath::RandRange(ChangeMinSeconds, ChangeMaxSeconds);
			return true;
		}
	}
	return false;
}

void UADWeatherSystem::Update(float DeltaSeconds)
{
	if (DeltaSeconds <= 0.0f)
	{
		return;
	}

	// Blend toward the target preset.
	if (TransitionProgress01 < 1.0f)
	{
		TransitionProgress01 = FMath::Min(TransitionProgress01 + DeltaSeconds / TransitionSeconds, 1.0f);
		if (TransitionProgress01 >= 1.0f)
		{
			const EADWeatherType Old = Current.Type;
			Current = Target;
			Blended = Current;
			OnWeatherChanged.Broadcast(Current.Type, Old);
			UE_LOG(LogApexDrive, Log, TEXT("Weather now %d (was %d)."),
				static_cast<int32>(Current.Type), static_cast<int32>(Old));
		}
		else
		{
			Blended = BlendPresets(Current, Target, TransitionProgress01);
		}
	}

	// Automatic changes (paused mid-transition to keep blends readable).
	if (bDynamicWeather && TransitionProgress01 >= 1.0f && Presets.Num() > 1)
	{
		TimeToAutoChange -= DeltaSeconds;
		if (TimeToAutoChange <= 0.0f)
		{
			AutoChangeWeather();
		}
	}

	// Wetness chases the blended target (rain wets, clear dries).
	const float WetTarget = Blended.WetnessTarget;
	if (Wetness < WetTarget)
	{
		Wetness = FMath::Min(Wetness + WetRatePerSecond * DeltaSeconds, WetTarget);
	}
	else if (Wetness > WetTarget)
	{
		Wetness = FMath::Max(Wetness - DryRatePerSecond * DeltaSeconds, WetTarget);
	}

	// Lightning clock (Storm presets with a rate configured).
	if (Blended.LightningPerMinute > 0.0f)
	{
		if (TimeToLightning < 0.0f)
		{
			TimeToLightning = FMath::RandRange(20.0f, 60.0f) / FMath::Max(Blended.LightningPerMinute, 0.1f);
		}
		TimeToLightning -= DeltaSeconds;
		if (TimeToLightning <= 0.0f)
		{
			TimeToLightning = FMath::RandRange(20.0f, 60.0f) / FMath::Max(Blended.LightningPerMinute, 0.1f);
			OnLightningStrike.Broadcast();
		}
	}
	else
	{
		TimeToLightning = -1.0f;
	}
}

void UADWeatherSystem::AutoChangeWeather()
{
	if (Presets.Num() < 2)
	{
		return;
	}
	AutoChangeOffset = (AutoChangeOffset + 1 + FMath::RandRange(0, Presets.Num() - 2)) % Presets.Num();
	const FADWeatherPreset& Next = Presets[AutoChangeOffset % Presets.Num()];
	if (Next.Type != Target.Type)
	{
		Target = Next;
		TransitionProgress01 = 0.0f;
		UE_LOG(LogApexDrive, Log, TEXT("Auto weather change to %d."), static_cast<int32>(Next.Type));
	}
	TimeToAutoChange = FMath::RandRange(ChangeMinSeconds, ChangeMaxSeconds);
}

FADWeatherPreset UADWeatherSystem::BlendPresets(const FADWeatherPreset& A, const FADWeatherPreset& B, float Alpha)
{
	FADWeatherPreset Out;
	Out.Type = Alpha < 0.5f ? A.Type : B.Type;
	Out.CloudCoverage = FMath::Lerp(A.CloudCoverage, B.CloudCoverage, Alpha);
	Out.RainIntensity = FMath::Lerp(A.RainIntensity, B.RainIntensity, Alpha);
	Out.FogDensity = FMath::Lerp(A.FogDensity, B.FogDensity, Alpha);
	Out.WindSpeedCMs = FMath::Lerp(A.WindSpeedCMs, B.WindSpeedCMs, Alpha);
	Out.LightningPerMinute = FMath::Lerp(A.LightningPerMinute, B.LightningPerMinute, Alpha);
	Out.WetnessTarget = FMath::Lerp(A.WetnessTarget, B.WetnessTarget, Alpha);
	Out.AmbientDimming = FMath::Lerp(A.AmbientDimming, B.AmbientDimming, Alpha);
	return Out;
}
