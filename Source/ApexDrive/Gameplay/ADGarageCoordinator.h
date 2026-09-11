// ADGarageCoordinator.h - Garage pawn movement + loadout application.
// Location: Source/ApexDrive/Gameplay/ADGarageCoordinator.h
//
// Gameplay glue: owns live pawn movement for owned instances (spawn on
// retrieve, destroy on store), possession handoff, upgrade-modifier
// application (Core interface) and generic paint application. The
// progression manager owns all data; this class owns actors. No Tick.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ADGarageCoordinator.generated.h"

class AADProgressionManager;

/**
 * AADGarageCoordinator - bridges garage data ops to live pawns.
 * Place one next to the progression manager in garage levels.
 */
UCLASS()
class AADGarageCoordinator : public AActor
{
	GENERATED_BODY()

public:
	AADGarageCoordinator();

	/** Spawns + possesses the manager's active vehicle at a garage (test/debug path). */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Progression")
	bool SpawnActiveVehicleAtGarage(FName GarageID);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(EEndPlayReason::Type EndPlayReason) override;

private:
	/** Manager stored an instance: destroy its live pawn. */
	UFUNCTION()
	void HandleVehicleStored(FName GarageID, FGuid InstanceID);

	/** Manager retrieved an instance: spawn, load out, possess. */
	UFUNCTION()
	void HandleVehicleRetrieved(FName GarageID, FGuid InstanceID);

	/** Spawns an owned instance at a transform (null on failure). */
	AActor* SpawnInstance(FGuid InstanceID, const FTransform& SpawnTransform);

	/** Applies upgrades (Core interface) + paint (generic MID param). */
	void ApplyLoadout(AActor* Pawn, FGuid InstanceID);

	/** Possesses a spawned pawn with the first local player controller. */
	void PossessSpawned(AActor* Pawn);

	TWeakObjectPtr<AADProgressionManager> ProgressionManager = nullptr;

	/** Live pawns by instance (despawned on store). */
	UPROPERTY()
	TMap<FGuid, TObjectPtr<AActor>> LivePawns;
};
