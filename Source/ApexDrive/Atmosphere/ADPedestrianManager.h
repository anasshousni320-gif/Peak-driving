// ADPedestrianManager.h - Scalable ambient foot-traffic population.
// Location: Source/ApexDrive/Atmosphere/ADPedestrianManager.h
//
// Owns pedestrian spawning (weighted types, player band, lane-snapped),
// rerouting idlers, distance despawn and the hard cap. 1 Hz tick, no scans
// beyond one provider query per spawn. Density target is pushed by the
// density manager; traffic is never touched here.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Atmosphere/ADAtmosphereTypes.h"
#include "ADPedestrianManager.generated.h"

class AADPedestrian;
class IADPoliceRouteProvider;
class UADAtmosphereConfigDataAsset;

/**
 * AADPedestrianManager - capped, band-gated pedestrian population.
 */
UCLASS()
class AADPedestrianManager : public AActor
{
	GENERATED_BODY()

public:
	AADPedestrianManager();

	//~ AActor interface
	virtual void Tick(float DeltaSeconds) override;

	/** Finds the level's manager (single instance expected). */
	static AADPedestrianManager* Get(const UWorld* World);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere")
	TObjectPtr<UADAtmosphereConfigDataAsset> AtmosphereConfig = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Atmosphere")
	bool bPedestriansEnabled = true;

	/** Density-manager policy input (clamped to the hard cap). */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Atmosphere")
	void SetDensityTarget(int32 TargetCount);

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Atmosphere")
	int32 GetPedestrianCount() const;

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Atmosphere")
	int32 GetDensityTarget() const { return DensityTarget; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(EEndPlayReason::Type EndPlayReason) override;

private:
	/** Spawns toward the target (max 2 per tick). */
	void UpdateSpawning(const FVector& PlayerLocation);

	/** Retires far peds; reroutes idlers. */
	void UpdatePopulation(const FVector& PlayerLocation);

	/** Weighted type pick (null when the catalogue is empty). */
	const FADPedestrianType* PickType() const;

	/** Assigns a fresh route (30% crossing routes when provider data exists). */
	void AssignRoute(AADPedestrian* Ped);

	bool GetPlayerLocation(FVector& OutLocation) const;
	IADPoliceRouteProvider* ResolveRouteProvider();

	UPROPERTY()
	TArray<TObjectPtr<AADPedestrian>> ActivePeds;

	int32 DensityTarget = 0;
	IADPoliceRouteProvider* RouteProvider = nullptr;
};
