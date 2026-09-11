// ADVehicleOwnership.h - Owned vehicle instances + active vehicle.
// Location: Source/ApexDrive/Progression/ADVehicleOwnership.h
//
// Data-only ownership: instance records keyed by stable FGuid, one active
// instance, capacity + duplicate validation. Prices/levels gate in the
// manager (it owns the catalogue); this class guards identity + capacity.
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Progression/ADProgressionTypes.h"
#include "ADVehicleOwnership.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FADOwnershipChanged);

/**
 * UADVehicleOwnership - instance registry. Lookup by GUID is O(1) (map);
 * UPROPERTY arrays are the save/enumeration shape.
 */
UCLASS()
class UADVehicleOwnership : public UObject
{
	GENERATED_BODY()

public:
	void Initialize(int32 InMaxOwned);

	/** Adds a record (fresh GUID); null when at capacity. */
	FGuid AcquireVehicle(FName VehicleID);

	/** Removes an instance with its data; false when unknown. */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Progression")
	bool RemoveVehicle(FGuid InstanceID);

	/** Makes an owned instance active; false when unknown. */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Progression")
	bool SetActiveVehicle(FGuid InstanceID);

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Progression")
	bool OwnsVehicle(FGuid InstanceID) const;

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Progression")
	bool GetOwnedVehicle(FGuid InstanceID, FADOwnedVehicle& OutRecord) const;

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Progression")
	TArray<FADOwnedVehicle> GetOwnedVehicles() const { return OwnedVehicles; }

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Progression")
	int32 GetOwnedCount() const { return OwnedVehicles.Num(); }

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Progression")
	FGuid GetActiveInstanceID() const { return ActiveInstanceID; }

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Progression")
	bool IsAtCapacity() const { return OwnedVehicles.Num() >= MaxOwned; }

	//~ Save support ----------------------------------------------------------------------
	void LoadState(const TArray<FADOwnedVehicle>& SavedVehicles, FGuid SavedActive);

	UPROPERTY(BlueprintAssignable, Category = "ApexDrive|Progression")
	FADOwnershipChanged OnOwnershipChanged;

private:
	int32 FindIndex(FGuid InstanceID) const;

	UPROPERTY()
	TArray<FADOwnedVehicle> OwnedVehicles;

	UPROPERTY()
	FGuid ActiveInstanceID;

	int32 MaxOwned = 10;
};
