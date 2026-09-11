// ADAutoQualityManager.cpp - Implementation of AADAutoQualityManager.
// Location: Source/ApexDrive/Gameplay/ADAutoQualityManager.cpp
#include "Gameplay/ADAutoQualityManager.h"

#include "ApexDrive.h" // LogApexDrive
#include "Atmosphere/ADDensityManager.h"
#include "Atmosphere/ADAtmosphereManager.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

namespace
{
	/** EMA smoothing (0.1 = slow, stable; tick is 1 Hz). */
	constexpr float ADEMAAlpha = 0.25f;
}

AADAutoQualityManager::AADAutoQualityManager()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 1.0f;
}

void AADAutoQualityManager::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bAutoQualityEnabled || DeltaSeconds <= 0.0f)
	{
		return;
	}
	// Tick interval is 1 Hz, so DeltaSeconds approximates the average frame.
	FrameTimeEMA = FrameTimeEMA * (1.0f - ADEMAAlpha) + DeltaSeconds * 1000.0f * ADEMAAlpha;

	bool bStepped = false;
	if (FrameTimeEMA > DowngradeFrameMs && QualityLevel < 3)
	{
		SustainTimer += 1.0f;
		if (SustainTimer >= StepSustainSeconds)
		{
			++QualityLevel;
			bStepped = true;
		}
	}
	else if (FrameTimeEMA < UpgradeFrameMs && QualityLevel > 0)
	{
		SustainTimer += 1.0f;
		if (SustainTimer >= StepSustainSeconds * 2.0f) // Recover twice as slowly.
		{
			--QualityLevel;
			bStepped = true;
		}
	}
	else
	{
		SustainTimer = 0.0f;
	}
	if (bStepped)
	{
		SustainTimer = 0.0f;
		ApplyLevel();
		UE_LOG(LogApexDrive, Log, TEXT("Auto quality -> level %d (EMA %.1f ms)."), QualityLevel, FrameTimeEMA);
	}
}

void AADAutoQualityManager::BeginPlay()
{
	Super::BeginPlay();
	ApplyLevel();
}

void AADAutoQualityManager::ApplyLevel()
{
	UWorld* World = GetWorld();
	AADDensityManager* Density = AADDensityManager::Get(World);
	AADAtmosphereManager* Atmosphere = AADAtmosphereManager::Get(World);

	// L0 full; L1 fewer peds; L2 + capped traffic; L3 + no rain VFX.
	const float PedScale = QualityLevel <= 0 ? 1.0f : (QualityLevel == 1 ? 0.6f : 0.35f);
	const int32 TrafficCap = QualityLevel <= 1 ? 2 : (QualityLevel == 2 ? 1 : 0);
	if (Density)
	{
		Density->SetPopulationScale(PedScale);
		Density->SetTrafficCap(TrafficCap);
	}
	if (Atmosphere)
	{
		Atmosphere->SetRainVFXEnabled(QualityLevel < 3);
	}
}
