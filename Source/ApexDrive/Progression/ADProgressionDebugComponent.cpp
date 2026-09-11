// ADProgressionDebugComponent.cpp - Implementation of UADProgressionDebugComponent.
// Location: Source/ApexDrive/Progression/ADProgressionDebugComponent.cpp
#include "Progression/ADProgressionDebugComponent.h"

#include "ApexDrive.h" // LogApexDrive
#include "Core/ADDeveloperSettings.h"
#include "Progression/ADProgressionManager.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

namespace
{
	constexpr int32 ADProgressionDebugScreenKey = 9002;
}

UADProgressionDebugComponent::UADProgressionDebugComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.25f;
#if UE_BUILD_SHIPPING
	PrimaryComponentTick.bCanEverTick = false;
#endif
}

void UADProgressionDebugComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

#if UE_BUILD_SHIPPING
	return;
#else
	if (!bEnableProgressionDebug)
	{
		return;
	}
	const UADDeveloperSettings* DevSettings = GetDefault<UADDeveloperSettings>();
	if (!DevSettings || !DevSettings->bShowDebugOverlays)
	{
		return;
	}
	AADProgressionManager* Manager = CachedManager.Get();
	if (!IsValid(Manager))
	{
		Manager = AADProgressionManager::Get(GetWorld());
		CachedManager = Manager;
	}
	if (!IsValid(Manager) || !GEngine)
	{
		return;
	}
	GEngine->AddOnScreenDebugMessage(ADProgressionDebugScreenKey, 0.3f, FColor::Green, Manager->GetDebugText());
#endif
}

void UADProgressionDebugComponent::BeginPlay()
{
	Super::BeginPlay();
#if !UE_BUILD_SHIPPING
	CachedManager = AADProgressionManager::Get(GetWorld());
#endif
}
