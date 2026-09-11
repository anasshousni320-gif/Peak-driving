// ADTimeOfDay.cpp - Implementation of UADTimeOfDay.
// Location: Source/ApexDrive/Atmosphere/ADTimeOfDay.cpp
#include "Atmosphere/ADTimeOfDay.h"

#include "ApexDrive.h" // LogApexDrive

void UADTimeOfDay::Initialize(float InStartHour, float InHoursPerSecond)
{
	TimeHours = FMath::Fmod(FMath::Abs(InStartHour), 24.0f);
	HoursPerSecond = FMath::Max(InHoursPerSecond, 0.0f);
	bIsNight = GetNightFactor() >= 0.5f;
}

void UADTimeOfDay::Update(float DeltaSeconds)
{
	if (DeltaSeconds <= 0.0f || HoursPerSecond <= 0.0f)
	{
		return;
	}
	TimeHours = FMath::Fmod(TimeHours + DeltaSeconds * HoursPerSecond, 24.0f);
	const bool bNowNight = GetNightFactor() >= 0.5f;
	if (bNowNight != bIsNight)
	{
		bIsNight = bNowNight;
		OnDayNightChanged.Broadcast(bIsNight);
		UE_LOG(LogApexDrive, Log, TEXT("Day/night flip: %s (%.2fh)."), bIsNight ? TEXT("night") : TEXT("day"), TimeHours);
	}
	OnTimeChanged.Broadcast(TimeHours, bIsNight);
}

void UADTimeOfDay::SetTimeHours(float NewHours)
{
	TimeHours = FMath::Fmod(FMath::Abs(NewHours), 24.0f);
	const bool bNowNight = GetNightFactor() >= 0.5f;
	if (bNowNight != bIsNight)
	{
		bIsNight = bNowNight;
		OnDayNightChanged.Broadcast(bIsNight);
	}
}
