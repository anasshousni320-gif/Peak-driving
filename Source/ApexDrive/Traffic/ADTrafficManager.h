// ADTrafficManager.h - Central traffic population & performance owner.
// Location: Source/ApexDrive/Traffic/ADTrafficManager.h
//
// One manager per level (found or spawned by the game mode flow; the test
// level places one). Owns: active traffic registry, density targets, spawn/
// despawn decisions, per-vehicle update scheduling (LOC thinning) and the
// debug views. Controllers never spawn/despawn anything themselves.
//
// All tunables come from UADTrafficConfigDataAsset; this class holds no
// gameplay constants (Step 6 §29).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Math/RandomStream.h"
#include "Core/ADExternalAgentRegistry.h"
#include "ADTrafficTypes.h"
#include "ADTrafficManager.generated.h"

class AADRoadGraph;
class AADRoadSegment;
class AADTrafficIntersection;
class UADTrafficConfigDataAsset;
class UADTrafficControllerComponent;
class IADTrafficControllable;
struct FADLane;

/** One active traffic vehicle as the manager tracks it. */
USTRUCT()
struct FADTrafficEntry
{
	GENERATED_BODY()

	UPROPERTY()
	TWeakObjectPtr<AActor> Actor = nullptr;

	UPROPERTY()
	TWeakObjectPtr<UADTrafficControllerComponent> Controller = nullptr;
};

UCLASS()
class AADTrafficManager : public AActor, public IADExternalAgentRegistry
{
	GENERATED_BODY()

public:
	AADTrafficManager();

	//~ IADExternalAgentRegistry interface (generic perception extension, Step 9)
	// External actors (police units, event blockers, future breakdowns) join
	// traffic PERCEPTION only: no control, no spawn ownership, no police or
	// event concepts in this class.
	virtual void RegisterExternalAgent(AActor* Agent) override;
	virtual void UnregisterExternalAgent(AActor* Agent) override;

	//~ AActor interface
	virtual void Tick(float DeltaSeconds) override;

	/** Finds the level's manager (single instance expected). */
	static AADTrafficManager* Get(const UWorld* World);

	//~ Configuration -------------------------------------------------------------
	/** Traffic config asset (falls back to the engine-default asset list below). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic")
	TObjectPtr<UADTrafficConfigDataAsset> TrafficConfig = nullptr;

	/** Current density preset (switchable at runtime for Test 7). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic")
	EADTrafficDensity Density = EADTrafficDensity::Medium;

	/** Master switch (accessibility/dev): freeze all spawning and despawning. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic")
	bool bTrafficEnabled = true;

	//~ Debug views (all additionally gated by UADDeveloperSettings::bShowDebugOverlays) ----
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Debug")
	bool bDrawRoadGraph = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Debug")
	bool bDrawLanes = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Debug")
	bool bDrawVehicles = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Debug")
	bool bDrawIntersections = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Debug")
	bool bDrawSpawnZones = false;

	//~ Queries -----------------------------------------------------------------------
	/** Agent views for controllers' perception (fresh values, rebuilt each manager tick). */
	const TArray<FADTrafficAgentView>& GetAgentViews() const { return AgentViews; }

	/** Stats snapshot (debug/telemetry). */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Traffic")
	FADTrafficStats GetStats() const { return Stats; }

	/** Resolved config (may be null until assigned/found). */
	const UADTrafficConfigDataAsset* GetTrafficConfig() const { return TrafficConfig; }

	/** Counter hook for the recovery statistic (controllers report). */
	void AddRecovery() { ++Stats.RecoveriesTotal; }

	/** Active-vehicle target for the current density (from config). */
	int32 GetTargetVehicleCount() const;

protected:
	virtual void BeginPlay() override;

private:
	//~ Update pipeline (manager-tick, throttled) ----------------------------------
	/** Rebuilds the agent-view array from the registry. */
	void RebuildAgentViews();

	/** Spawns up to MaxSpawnsPerUpdate vehicles toward the target count. */
	void UpdateSpawning();

	/** Removes far/stale vehicles. */
	void UpdateDespawning();

	/** Applies per-vehicle update thinning by distance (performance §26). */
	void UpdateVehicleScheduling();

	//~ Spawning helpers ---------------------------------------------------------------
	/** Candidate lanes ahead of/behind the player (spawn band). */
	void CollectSpawnCandidates(TArray<TTuple<AADRoadSegment*, bool, int32, float>>& OutCandidates) const;

	/** True when the lane point + forward clearance is free of agents and the player. */
	bool IsLanePointClear(const AADRoadSegment& Segment, const FADLane& Lane, float S) const;

	/** Weighted random pick from the configured vehicle set (null when unset). */
	TSubclassOf<AActor> PickVehicleClass();

	/** Player pawn location (false when no player pawn exists). */
	bool GetPlayerLocation(FVector& OutLocation) const;

	/** Spawns one vehicle on the given lane; returns the controller (null on failure). */
	UADTrafficControllerComponent* SpawnVehicleOnLane(AADRoadSegment* Segment, bool bAlong, int32 LaneIndex, float S);

	//~ Debug drawing --------------------------------------------------------------
	void DrawDebugViews();

	//~ State ------------------------------------------------------------------------
	UPROPERTY()
	TArray<FADTrafficEntry> ActiveTraffic;

	/** Perception array consumed by controllers (cleared + rebuilt per manager tick). */
	TArray<FADTrafficAgentView> AgentViews;

	/** Weak external perception entries (police, blockers); stale pruned on rebuild. */
	TArray<TWeakObjectPtr<AActor>> ExternalAgents;

	FADTrafficStats Stats;

	/** Accumulates time for the throttled manager update. */
	float TimeSinceUpdateSeconds = 0.0f;

	/** Deterministic per-session seed for spawn variation. */
	FRandomStream SpawnRng;
};
