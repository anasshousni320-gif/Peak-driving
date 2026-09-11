// ADAtmosphereDebugComponent.cpp - Implementation of UADAtmosphereDebugComponent.
// Location: Source/ApexDrive/Atmosphere/ADAtmosphereDebugComponent.cpp
#include "Atmosphere/ADAtmosphereDebugComponent.h"

#include "ApexDrive.h" // LogApexDrive
#include "Core/ADDeveloperSettings.h"
#include "Atmosphere/ADAtmosphereManager.h"
#include "Atmosphere/ADDensityManager.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

namespace
{
	constexpr int32 ADAtmosphereDebugScreenKey = 9003;
}

UADAtmosphereDebugComponent::UADAtmosphereDebugComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.25f;
#if UE_BUILD_SHIPPING
	PrimaryComponentTick.bCanEverTick = false;
#endif
}

void UADAtmosphereDebugComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

#if UE_BUILD_SHIPPING
	return;
#else
	if (!bEnableAtmosphereDebug)
	{
		return;
	}
	const UADDeveloperSettings* DevSettings = GetDefault<UADDeveloperSettings>();
	if (!DevSettings || !DevSettings->bShowDebugOverlays)
	{
		return;
	}
	AADAtmosphereManager* Atmosphere = CachedAtmosphere.Get();
	if (!IsValid(Atmosphere))
	{
		Atmosphere = AADAtmosphereManager::Get(GetWorld());
		CachedAtmosphere = Atmosphere;
	}
	AADDensityManager* Density = CachedDensity.Get();
	if (!IsValid(Density))
	{
		Density = AADDensityManager::Get(GetWorld());
		CachedDensity = Density;
	}
	if (!IsValid(Atmosphere) || !GEngine)
	{
		return;
	}
	const FADAtmosphereTelemetry T = Atmosphere->GetTelemetry();
	const int32 Hours = FMath::FloorToInt(T.TimeHours);
	const int32 Minutes = FMath::FloorToInt((T.TimeHours - Hours) * 60.0f);
	const FADDensityPolicy Policy = IsValid(Density) ? Density->GetPolicy() : FADDensityPolicy();
	const float FrameMs = DeltaTime * 1000.0f;
	const FString Text = FString::Printf(
		TEXT("%02d:%02d %s | W:%d %.0f%% | rain %.2f wet %.2f\npeds %d/%d | traffic %d | %s | %.1f ms"),
		Hours, Minutes, T.bIsNight ? TEXT("night") : TEXT("day"),
		static_cast<int32>(T.Weather), T.TransitionProgress01 * 100.0f,
		T.RainIntensity, T.Wetness, T.PedestrianCount, T.PedestrianTarget,
		Policy.TrafficLevel, *T.AmbienceTag.ToString(), FrameMs);
	GEngine->AddOnScreenDebugMessage(ADAtmosphereDebugScreenKey, 0.3f, FColor::Cyan, Text);
#endif
}

void UADAtmosphereDebugComponent::BeginPlay()
{
	Super::BeginPlay();
#if !UE_BUILD_SHIPPING
	CachedAtmosphere = AADAtmosphereManager::Get(GetWorld());
	CachedDensity = AADDensityManager::Get(GetWorld());
#endif
}
