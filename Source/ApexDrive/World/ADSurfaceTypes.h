// ADSurfaceTypes.h - Surface classification for vehicle testing.
// Location: Source/ApexDrive/World/ADSurfaceTypes.h
//
// Surface grip is NEVER faked with velocity changes: Chaos combines the
// contact physical material's friction with the tire friction directly in
// the solver. This unit only *classifies* which surface the vehicle is on
// (for telemetry, audio hooks, and tuning readouts) by mapping the
// UPhysicalMaterial reported per wheel (FWheelStatus.PhysMaterial) to a
// project enum.
//
// Producers: whoever creates drivable surfaces registers their physical
// materials (AADTestTrackBuilder does this in BeginPlay).
// Consumers: UADVehicleTelemetryComponent (ground surface readout), later
// audio (surface-based tire sounds).
#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ADSurfaceTypes.generated.h"

class UPhysicalMaterial;

/** Test-track surface categories. Values match the Section 6 Area F set. */
UENUM(BlueprintType)
enum class EADSurfaceType : uint8
{
	/** No contact or unregistered physical material. */
	Unknown,
	/** Dry asphalt: reference grip (Friction ~1.0). */
	Asphalt,
	/** Wet/slippery asphalt (Friction ~0.5). */
	WetAsphalt,
	/** Off-road gravel (Friction ~0.6, bumpy). */
	Gravel,
	/** Deliberately low-grip test pad (Friction ~0.2, ice-like). */
	LowGrip
};

/**
 * UADSurfaceTypeLibrary
 *
 * Tiny runtime registry: physical material -> EADSurfaceType.
 * Static state is intentional and dev-safe: entries are registered by world
 * objects (test track) at BeginPlay and looked up per frame by telemetry.
 * Unregistered materials classify as Unknown.
 */
UCLASS()
class UADSurfaceTypeLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Registers a mapping (overwrites an existing entry for the same material). */
	static void RegisterPhysicalMaterial(const UPhysicalMaterial* Material, EADSurfaceType SurfaceType);

	/** Removes a mapping (called on EndPlay by the registrar). */
	static void UnregisterPhysicalMaterial(const UPhysicalMaterial* Material);

	/** Classifies a physical material. Null/unknown -> Unknown. */
	static EADSurfaceType GetSurfaceType(const UPhysicalMaterial* Material);

	/** True when Material is registered as SurfaceType. Convenience for tests. */
	static bool IsSurfaceType(const UPhysicalMaterial* Material, EADSurfaceType SurfaceType);

	/** Test hook: forgets every registration. */
	static void ClearRegistrations();

private:
	static TMap<TWeakObjectPtr<const UPhysicalMaterial>, EADSurfaceType>& GetRegistry();
};
