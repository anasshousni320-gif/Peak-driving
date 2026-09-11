// ADAtmosphereConfigDataAsset.cpp - Implementation of UADAtmosphereConfigDataAsset.
// Location: Source/ApexDrive/Atmosphere/ADAtmosphereConfigDataAsset.cpp
#include "Atmosphere/ADAtmosphereConfigDataAsset.h"

FPrimaryAssetId UADAtmosphereConfigDataAsset::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(TEXT("ADAtmosphere"), GetFName());
}

const FADWeatherPreset* UADAtmosphereConfigDataAsset::FindPreset(EADWeatherType Type) const
{
	for (const FADWeatherPreset& Preset : WeatherPresets)
	{
		if (Preset.Type == Type)
		{
			return &Preset;
		}
	}
	return nullptr;
}

bool UADAtmosphereConfigDataAsset::ValidateConfig(FString& OutError) const
{
	if (WeatherPresets.Num() == 0)
	{
		OutError = TEXT("WeatherPresets is empty (first entry is the default).");
		return false;
	}
	TSet<EADWeatherType> SeenWeather;
	for (const FADWeatherPreset& Preset : WeatherPresets)
	{
		if (SeenWeather.Contains(Preset.Type))
		{
			OutError = TEXT("Duplicate weather preset type.");
			return false;
		}
		SeenWeather.Add(Preset.Type);
	}

	TSet<FName> SeenPedTypes;
	float TotalWeight = 0.0f;
	for (const FADPedestrianType& Type : PedestrianTypes)
	{
		if (Type.TypeID.IsNone() || SeenPedTypes.Contains(Type.TypeID))
		{
			OutError = TEXT("PedestrianTypes need unique non-empty TypeIDs.");
			return false;
		}
		SeenPedTypes.Add(Type.TypeID);
		TotalWeight += FMath::Max(Type.RelativeWeight, 0.0f);
		if (!Type.PawnClass)
		{
			OutError = FString::Printf(TEXT("Pedestrian %s has no pawn class."), *Type.TypeID.ToString());
			return false;
		}
	}
	if (PedestrianTypes.Num() > 0 && TotalWeight <= 0.0f)
	{
		OutError = TEXT("Pedestrian weights sum to zero; nothing can spawn.");
		return false;
	}

	if (MaxPedestrians <= 0 || BasePedestrianCount < 0 || BasePedestrianCount > MaxPedestrians)
	{
		OutError = TEXT("Pedestrian counts inconsistent (0 <= base <= max).");
		return false;
	}
	if (PedSpawnMinCM >= PedSpawnMaxCM || PedDespawnCM <= PedSpawnMaxCM)
	{
		OutError = TEXT("Pedestrian spawn band inconsistent (min < max < despawn).");
		return false;
	}
	if (WeatherChangeMinSeconds > WeatherChangeMaxSeconds || AmbienceFadeSeconds <= 0.0f)
	{
		OutError = TEXT("Weather/ambience timings inconsistent.");
		return false;
	}
	OutError.Reset();
	return true;
}
