// ADDistrictSurfaceComponent.h - Registers district surface physical materials.
// Location: Source/ApexDrive/World/ADDistrictSurfaceComponent.h
//
// Bridges district ground meshes to the Step 3.5 surface library
// (UADSurfaceTypeLibrary). The library comment explicitly anticipated a
// registrar ("whoever creates drivable surfaces registers their physical
// materials"); the test track's builder never existed, so the district ships
// the registrar instead: one component on a level controller actor registers
// physical material -> EADSurfaceType mappings at BeginPlay and cleans them
// up on EndPlay. Telemetry's ground-surface readout then works district-wide.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "World/ADSurfaceTypes.h"
#include "ADDistrictSurfaceComponent.generated.h"

class UPhysicalMaterial;

/** One physical material -> surface classification mapping. */
USTRUCT(BlueprintType)
struct FADDistrictSurfaceMapping
{
	GENERATED_BODY()

	/** Physical material asset used by district ground/road meshes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|District")
	TObjectPtr<const UPhysicalMaterial> PhysicalMaterial = nullptr;

	/** Surface classification reported by telemetry when wheels contact it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|District")
	EADSurfaceType SurfaceType = EADSurfaceType::Asphalt;
};

/**
 * UADDistrictSurfaceComponent
 *
 * Level-owned registrar (attach to a district controller actor). C++ has no
 * physical materials to reference, so mappings are authored on a Blueprint
 * subclass. Overlapping registrars are safe: the library overwrites
 * per-material mappings and per-material cleanup on EndPlay never touches
 * mappings owned by other registrars.
 */
UCLASS(ClassGroup = (ApexDrive), meta = (BlueprintSpawnableComponent))
class UADDistrictSurfaceComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UADDistrictSurfaceComponent();

protected:
	//~ UActorComponent interface
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Physical materials to register as district drivable surfaces. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|District")
	TArray<FADDistrictSurfaceMapping> SurfaceMappings;
};
