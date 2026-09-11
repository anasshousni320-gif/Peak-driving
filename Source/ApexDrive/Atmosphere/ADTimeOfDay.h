// ADTimeOfDay.h - Time progression + sun position math.
// Location: Source/ApexDrive/Atmosphere/ADTimeOfDay.h
//
// World-free clock: advances hours, wraps at 24, broadcasts day/night flips.
// Consumers (light application, density, ambience) read it; it touches no
// lights or actors itself.
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Atmosphere/ADAtmosphereTypes.h"
#include "ADTimeOfDay.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FADTimeChanged, float, TimeHours, bool, bIsNight);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FADDayNightChanged, bool, bIsNight);

/**
 * UADTimeOfDay - 24-hour clock with configurable speed.
 */
UCLASS()
class UADTimeOfDay : public UObject
{
	GENERATED_BODY()

public:
	void Initialize(float InStartHour, float InHoursPerSecond);

	/** Advances the clock (negative deltas ignored). */
	void Update(float DeltaSeconds);

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Atmosphere")
	float GetTimeHours() const { return TimeHours; }

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Atmosphere")
	bool IsNight() const { return bIsNight; }

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Atmosphere")
	float GetSunElevation() const { return ADSunElevationDegrees(TimeHours); }

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Atmosphere")
	float GetNightFactor() const { return ADNightFactor(GetSunElevation()); }

	/** Debug/test time set (wraps into 0..24). */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Atmosphere")
	void SetTimeHours(float NewHours);

	UPROPERTY(BlueprintAssignable, Category = "ApexDrive|Atmosphere")
	FADTimeChanged OnTimeChanged;

	UPROPERTY(BlueprintAssignable, Category = "ApexDrive|Atmosphere")
	FADDayNightChanged OnDayNightChanged;

private:
	float TimeHours = 12.0f;
	float HoursPerSecond = 0.008f;
	bool bIsNight = false;
};
