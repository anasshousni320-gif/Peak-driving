// ADPoliceManager.h - Central police coordinator + wanted-system owner.
// Location: Source/ApexDrive/Police/ADPoliceManager.h
//
// One manager per level. Owns: UADWantedSystem, the police-unit registry,
// pursuit assignment within data-driven budgets, capped spawn/despawn, and
// the incident intake (ReportIncident) every other system calls through.
// Actuation reaches pawns only via Core interfaces; Traffic/ / Vehicles/ /
// Missions/ headers never appear here (or in any Police/ file).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Police/ADPoliceTypes.h"
#include "ADPoliceManager.generated.h"

class APawn;
class IADExternalAgentRegistry;
class IADPoliceRouteProvider;
class UADPoliceConfigDataAsset;
class UADPoliceControllerComponent;
class UADWantedSystem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FADPursuitChanged, bool, bPursuitActive, int32, PursuerCount);

/** One live police unit as the manager tracks it. */
USTRUCT()
struct FADPoliceEntry
{
	GENERATED_BODY()

	UPROPERTY()
	TWeakObjectPtr<AActor> Actor = nullptr;

	UPROPERTY()
	TWeakObjectPtr<UADPoliceControllerComponent> Controller = nullptr;
};

/**
 * AADPoliceManager - spawns, assigns and cleans up police units.
 *
 * Tick 0.5 s, early-out branches when Clear and at patrol strength. Mission
 * integration arrives through ReportIncident/ForceWanted (wired by Gameplay
 * glue, never by including mission headers).
 */
UCLASS()
class AADPoliceManager : public AActor
{
	GENERATED_BODY()

public:
	AADPoliceManager();

	//~ AActor interface
	virtual void Tick(float DeltaSeconds) override;

	/** Finds the level's manager (single instance expected). */
	static AADPoliceManager* Get(const UWorld* World);

	//~ Configuration -------------------------------------------------------------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Police")
	TObjectPtr<UADPoliceConfigDataAsset> PoliceConfig = nullptr;

	/** Master switch: false freezes spawning, despawns pursuit units. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Police")
	bool bPoliceEnabled = true;

	//~ Debug views (additionally gated by bShowDebugOverlays) ----------------------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Police|Debug")
	bool bDrawDetection = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Police|Debug")
	bool bDrawPursuit = true;

	//~ Incident intake (any system: collisions, missions, debug) --------------------
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Police")
	void ReportIncident(const FADIncidentReport& Report);

	/** Direct heat set (mission bridge / debug). */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Police")
	void ForceWanted(float HeatAmount);

	/** Full reset (level reload / debug). */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Police")
	void ResetPolice();

	//~ Queries (UI/debug read these) -----------------------------------------------------
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Police")
	FADPoliceTelemetry GetPoliceTelemetry() const;

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Police")
	EADWantedState GetWantedState() const;

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Police")
	int32 GetWantedLevel() const;

	UADWantedSystem* GetWantedSystem() const { return WantedSystem; }

	//~ Events ----------------------------------------------------------------------------
	UPROPERTY(BlueprintAssignable, Category = "ApexDrive|Police")
	FADPursuitChanged OnPursuitChanged;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(EEndPlayReason::Type EndPlayReason) override;

private:
	//~ Update stages (manager tick, throttled) --------------------------------------
	void UpdateDetection(float DeltaSeconds, APawn* PlayerPawn);
	void UpdateAssignment(APawn* PlayerPawn);
	void UpdateSpawning(APawn* PlayerPawn);
	void UpdateDespawning(APawn* PlayerPawn);

	//~ Helpers ----------------------------------------------------------------------
	bool GetPlayerPawn(APawn*& OutPawn) const;
	IADPoliceRouteProvider* ResolveRouteProvider();
	IADExternalAgentRegistry* ResolveTrafficRegistry();

	/** Spawns one unit near a reference point (null on failure). */
	UADPoliceControllerComponent* SpawnPoliceUnit(const FVector& NearLocation);

	/** Destroys the entry's actor and unregisters it (swap-remove). */
	void RemoveUnit(int32 Index);

	int32 CountPursuers() const;
	void BroadcastPursuitIfChanged();

	/** Lost-sight hook: drops the unit into Search at its own position. */
	UFUNCTION()
	void HandleUnitTargetLost(UADPoliceControllerComponent* Controller);

	void DrawDebugViews(APawn* PlayerPawn) const;

	//~ State ------------------------------------------------------------------------
	UPROPERTY()
	TArray<FADPoliceEntry> ActivePolice;

	UPROPERTY()
	TObjectPtr<UADWantedSystem> WantedSystem = nullptr;

	IADPoliceRouteProvider* RouteProvider = nullptr;
	IADExternalAgentRegistry* TrafficRegistry = nullptr;

	int32 LastBroadcastPursuers = -1;
	bool bLastBroadcastPursuit = false;
};
