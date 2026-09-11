// ADWeatherDriven.h - Core-owned weather-parameter contract.
// Location: Source/ApexDrive/Core/ADWeatherDriven.h
//
// Designer-owned VFX/audio actors (e.g. a rain BP with Niagara) implement
// this to receive weather parameters. The atmosphere system depends only on
// it; effect implementations stay in Blueprints/assets.
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "ADWeatherDriven.generated.h"

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UADWeatherDriven : public UInterface
{
	GENERATED_BODY()
};

class IADWeatherDriven
{
	GENERATED_BODY()

public:
	/** Pushes normalized weather state (all 0..1 except wind in cm/s). */
	virtual void ApplyWeatherParameters(float RainIntensity, float FogDensity, float WindSpeedCMs, float Wetness) = 0;
};
