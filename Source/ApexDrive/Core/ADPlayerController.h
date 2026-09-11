// ADPlayerController.h - Player controller: input, camera, vehicle possession.
// Location: Source/ApexDrive/Core/ADPlayerController.h
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "ADPlayerController.generated.h"

class AADVehicle;

/**
 * AADPlayerController
 *
 * Owns session-wide player state and possession flow. It contains no vehicle
 * physics and no vehicle input code: it only calls public AADVehicle API
 * (Possess / UnPossess). Vehicle input itself lives in the vehicle's
 * UADVehicleInputComponent.
 */
UCLASS()
class AADPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AADPlayerController();

	//~ APlayerController interface
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;

	/** Possess a vehicle (non-vehicle pawns are rejected with a log). */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Possession")
	void PossessVehicle(AADVehicle* Vehicle);

	/** Exit the currently possessed vehicle, if any. */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Possession")
	void ExitVehicle();

	/** The vehicle currently possessed, or null. */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Possession")
	AADVehicle* GetPossessedVehicle() const;

protected:
	//~ APlayerController interface
	virtual void BeginPlay() override;

private:
	/** Relays the vehicle's exit action (uses possess/exit API only). */
	UFUNCTION()
	void HandleVehicleExitRequested();

	/** Cached for the exit action relay; cleared on unpossess. */
	TWeakObjectPtr<AADVehicle> PossessedVehicle = nullptr;
};
