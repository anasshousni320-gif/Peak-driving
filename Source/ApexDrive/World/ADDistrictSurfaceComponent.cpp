// ADDistrictSurfaceComponent.cpp - Implementation of UADDistrictSurfaceComponent.
// Location: Source/ApexDrive/World/ADDistrictSurfaceComponent.cpp
#include "World/ADDistrictSurfaceComponent.h"

#include "ApexDrive.h" // LogApexDrive

UADDistrictSurfaceComponent::UADDistrictSurfaceComponent()
{
	// Level-authority data: no per-frame work.
	PrimaryComponentTick.bCanEverTick = false;
}

void UADDistrictSurfaceComponent::BeginPlay()
{
	Super::BeginPlay();

	int32 RegisteredCount = 0;
	for (const FADDistrictSurfaceMapping& Mapping : SurfaceMappings)
	{
		if (Mapping.PhysicalMaterial)
		{
			UADSurfaceTypeLibrary::RegisterPhysicalMaterial(Mapping.PhysicalMaterial, Mapping.SurfaceType);
			++RegisteredCount;
		}
	}

	const FString OwnerName = GetOwner() ? GetOwner()->GetName() : TEXT("<null>");
	UE_LOG(LogApexDrive, Log, TEXT("DistrictSurfaceComponent on %s registered %d surface material(s)."),
		*OwnerName, RegisteredCount);
}

void UADDistrictSurfaceComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Per-material cleanup only: never ClearRegistrations() from world content
	// - another registrar (test tooling) may own its own entries.
	for (const FADDistrictSurfaceMapping& Mapping : SurfaceMappings)
	{
		if (Mapping.PhysicalMaterial)
		{
			UADSurfaceTypeLibrary::UnregisterPhysicalMaterial(Mapping.PhysicalMaterial);
		}
	}

	Super::EndPlay(EndPlayReason);
}
