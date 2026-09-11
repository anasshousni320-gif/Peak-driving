// ADGarage.h - Garage location + stored-vehicle roster.
// Location: Source/ApexDrive/Progression/ADGarage.h
//
// A placed garage: stable GarageID, capacity, and the stored instance list.
// Data + rules only: spawning/possession/modifier application happens in
// Gameplay glue (ADGarageCoordinator). No Tick.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ADGarage.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FADGarageChanged, FName, GarageID, int32, StoredCount);

/**
 * AADGarage - district garage pad. Stores instance IDs; the coordinator moves
 * the actual pawns. Unlock-gated garages validate through RequiredUnlockID.
 */
UCLASS()
class AADGarage : public AActor
{
	GENERATED_BODY()

public:
	AADGarage();

	/** Stable garage ID (save-compatible, never renamed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression")
	FName GarageID = NAME_None;

	/** Capacity override (<= 0 = config default). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression", meta = (ClampMin = "0"))
	int32 CapacityOverride = 0;

	/** Unlock required to use (None = open). Validated by the manager. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression")
	FName RequiredUnlockID = NAME_None;

	/** Finds a garage by ID (null when absent). */
	static AADGarage* FindGarage(const UWorld* World, FName GarageID);

	/** Stores an instance; false when full/duplicate/invalid. */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Progression")
	bool StoreVehicle(FGuid InstanceID, int32 DefaultCapacity);

	/** Removes an instance; false when absent. */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Progression")
	bool RetrieveVehicle(FGuid InstanceID);

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Progression")
	bool HoldsVehicle(FGuid InstanceID) const;

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Progression")
	TArray<FGuid> GetStoredVehicles() const { return StoredInstanceIDs; }

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Progression")
	int32 GetStoredCount() const { return StoredInstanceIDs.Num(); }

	int32 GetCapacity(int32 DefaultCapacity) const;

	//~ Save support ----------------------------------------------------------------------
	void LoadStored(const TArray<FGuid>& Stored);

	UPROPERTY(BlueprintAssignable, Category = "ApexDrive|Progression")
	FADGarageChanged OnGarageChanged;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY()
	TArray<FGuid> StoredInstanceIDs;
};
