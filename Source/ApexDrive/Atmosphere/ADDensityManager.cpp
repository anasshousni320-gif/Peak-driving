// ADDensityManager.cpp - Implementation of AADDensityManager.
// Location: Source/ApexDrive/Atmosphere/ADDensityManager.cpp
#include "Atmosphere/ADDensityManager.h"

#include "ApexDrive.h" // LogApexDrive
#include "Atmosphere/ADAtmosphereConfigDataAsset.h"
#include "Atmosphere/ADAtmosphereManager.h"
#include "Atmosphere/ADPedestrianManager.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"

AADDensityManager::AADDensityManager()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 2.0f;
}

void AADDensityManager::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bDensityEnabled || !AtmosphereConfig)
	{
		return;
	}
	if (!AtmosphereManager.IsValid())
	{
		AtmosphereManager = AADAtmosphereManager::Get(GetWorld());
	}
	if (!PedestrianManager.IsValid())
	{
		PedestrianManager = AADPedestrianManager::Get(GetWorld());
	}
	UpdatePolicy();
}

AADDensityManager* AADDensityManager::Get(const UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}
	return Cast<AADDensityManager>(UGameplayStatics::GetActorOfClass(World, AADDensityManager::StaticClass()));
}

void AADDensityManager::BeginPlay()
{
	Super::BeginPlay();
	UpdatePolicy();
	UE_LOG(LogApexDrive, Log, TEXT("Density manager ready."));
}

void AADDensityManager::UpdatePolicy()
{
	const AADAtmosphereManager* Atmosphere = AtmosphereManager.Get();
	const FADAtmosphereTelemetry Telemetry = IsValid(Atmosphere)
		? Atmosphere->GetTelemetry() : FADAtmosphereTelemetry();

	Policy = ComputePolicy(
		AtmosphereConfig->BasePedestrianCount, AtmosphereConfig->MaxPedestrians,
		Telemetry.bIsNight, Telemetry.Weather, Telemetry.RainIntensity,
		AtmosphereConfig->NightTrafficLevel, AtmosphereConfig->StormTrafficLevel,
		AtmosphereConfig->DefaultTrafficLevel,
		AtmosphereConfig->NightPedestrianFactor, AtmosphereConfig->StormPedestrianFactor);
	Policy.AmbienceTag = Telemetry.AmbienceTag;

	// Step 12 quality levers apply here (not in ComputePolicy) so the pure
	// function stays automation-testable and policy math stays reviewable.
	Policy.PedestrianTarget = FMath::Clamp(
		FMath::RoundToInt(Policy.PedestrianTarget * PopulationScale), 0,
		FMath::Max(AtmosphereConfig->MaxPedestrians, 0));
	Policy.TrafficLevel = FMath::Min(Policy.TrafficLevel, TrafficCapLevel);

	if (AADPedestrianManager* Peds = PedestrianManager.Get())
	{
		Peds->SetDensityTarget(Policy.PedestrianTarget);
	}
}

FADDensityPolicy AADDensityManager::ComputePolicy(int32 BaseCount, int32 MaxCount, bool bIsNight,
	EADWeatherType Weather, float RainIntensity, int32 NightTraffic, int32 StormTraffic,
	int32 DefaultTraffic, float NightFactor, float StormFactor)
{
	FADDensityPolicy Out;
	const bool bStorm = Weather == EADWeatherType::Storm
		|| Weather == EADWeatherType::HeavyRain
		|| RainIntensity >= 0.7f;

	float PedTarget = static_cast<float>(FMath::Max(BaseCount, 0));
	if (bIsNight)
	{
		PedTarget *= FMath::Clamp(NightFactor, 0.0f, 1.0f);
	}
	if (bStorm)
	{
		PedTarget *= FMath::Clamp(StormFactor, 0.0f, 1.0f);
	}
	Out.PedestrianTarget = FMath::Clamp(FMath::RoundToInt(PedTarget), 0, FMath::Max(MaxCount, 0));
	Out.TrafficLevel = bStorm ? FMath::Clamp(StormTraffic, 0, 2)
		: (bIsNight ? FMath::Clamp(NightTraffic, 0, 2) : FMath::Clamp(DefaultTraffic, 0, 2));
	return Out;
}
