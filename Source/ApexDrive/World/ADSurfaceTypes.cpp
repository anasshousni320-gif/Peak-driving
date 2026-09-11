// ADSurfaceTypes.cpp - Implementation of UADSurfaceTypeLibrary.
// Location: Source/ApexDrive/World/ADSurfaceTypes.cpp
#include "World/ADSurfaceTypes.h"

#include "ApexDrive.h" // LogApexDrive
#include "PhysicalMaterials/PhysicalMaterial.h"

TMap<TWeakObjectPtr<const UPhysicalMaterial>, EADSurfaceType>& UADSurfaceTypeLibrary::GetRegistry()
{
	// Function-local static: constructed on first use, torn down with the module.
	static TMap<TWeakObjectPtr<const UPhysicalMaterial>, EADSurfaceType> Registry;
	return Registry;
}

void UADSurfaceTypeLibrary::RegisterPhysicalMaterial(const UPhysicalMaterial* Material, EADSurfaceType SurfaceType)
{
	if (!Material)
	{
		return;
	}
	GetRegistry().Add(Material, SurfaceType);
}

void UADSurfaceTypeLibrary::UnregisterPhysicalMaterial(const UPhysicalMaterial* Material)
{
	if (!Material)
	{
		return;
	}
	GetRegistry().Remove(Material);
}

EADSurfaceType UADSurfaceTypeLibrary::GetSurfaceType(const UPhysicalMaterial* Material)
{
	if (!Material)
	{
		return EADSurfaceType::Unknown;
	}

	// Copy the weak ptr: the TMap Find cannot take a temporary pointer type
	// directly in older toolchains and a copy keeps the lookup unambiguous.
	const TWeakObjectPtr<const UPhysicalMaterial> Key(Material);
	if (const EADSurfaceType* Found = GetRegistry().Find(Key))
	{
		return *Found;
	}
	return EADSurfaceType::Unknown;
}

bool UADSurfaceTypeLibrary::IsSurfaceType(const UPhysicalMaterial* Material, EADSurfaceType SurfaceType)
{
	return GetSurfaceType(Material) == SurfaceType;
}

void UADSurfaceTypeLibrary::ClearRegistrations()
{
	GetRegistry().Empty();
}
