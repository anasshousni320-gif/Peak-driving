// ADAtmosphereTrafficBridge.cpp - Implementation of AADAtmosphereTrafficBridge.
// Location: Source/ApexDrive/Gameplay/ADAtmosphereTrafficBridge.cpp
#include "Gameplay/ADAtmosphereTrafficBridge.h"

#include "ApexDrive.h" // LogApexDrive
#include "Atmosphere/ADDensityManager.h"
#include "Traffic/ADTrafficManager.h"
#include "Traffic/ADTrafficTypes.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

AADAtmosphereTrafficBridge::AADAtmosphereTrafficBridge()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 2.5f; // Just slower than the density tick.
}

void AADAtmosphereTrafficBridge::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const AADDensityManager* Density = AADDensityManager::Get(GetWorld());
	AADTrafficManager* Traffic = AADTrafficManager::Get(GetWorld());
	if (!Density || !Traffic)
	{
		return;
	}
	const int32 Level = Density->GetPolicy().TrafficLevel;
	if (Level == LastAppliedLevel)
	{
		return;
	}
	LastAppliedLevel = Level;
	Traffic->Density = Level <= 0 ? EADTrafficDensity::Low
		: (Level >= 2 ? EADTrafficDensity::High : EADTrafficDensity::Medium);
	UE_LOG(LogApexDrive, Log, TEXT("Atmosphere bridge: traffic density -> %d."), Level);
}

void AADAtmosphereTrafficBridge::BeginPlay()
{
	Super::BeginPlay();
	LastAppliedLevel = -1;
}
