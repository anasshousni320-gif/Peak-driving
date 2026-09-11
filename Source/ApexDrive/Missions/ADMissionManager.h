// ADMissionManager.h - Central mission coordinator.
// Location: Source/ApexDrive/Missions/ADMissionManager.h
//
// One manager per level (place one in the district map). Owns: definition
// registry, per-mission states, the single active runtime, prerequisite
// evaluation, mission events for future UI, and the damage/target bridges
// that keep vehicle/traffic specifics OUT of the mission system.
//
// Layering: includes Core + Missions + engine headers only. The player is
// observed as a generic APawn (speed via IADTrafficControllable); traffic
// targets arrive as generic AActors. Never includes Vehicles/ or Traffic/.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Missions/ADMissionTypes.h"
#include "ADMissionManager.generated.h"

class APawn;
class UADMissionDefinition;
class UADMissionRuntime;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FADMissionStateChanged,
	FName, MissionID, EADMissionState, NewState);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FADMissionObjectiveUpdated,
	FName, MissionID, FName, ObjectiveID, EADMissionObjectiveState, NewState);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FADMissionRewardGranted,
	FName, MissionID, const FADMissionReward&, Reward);

/**
 * AADMissionManager
 *
 * Step 8 scope: single active mission, 10 Hz throttled updates, no Tick when
 * idle. Future systems (wanted level, garage, save) consume the delegates and
 * the snapshot APIs; they never reach into the runtime.
 */
UCLASS()
class AADMissionManager : public AActor
{
	GENERATED_BODY()

public:
	AADMissionManager();

	//~ AActor interface
	virtual void Tick(float DeltaSeconds) override;

	/** Finds the level's manager (single instance expected; null when absent). */
	static AADMissionManager* Get(const UWorld* World);

	//~ Registry ---------------------------------------------------------------
	/** Designer-registered mission set (DA_Mission_* assets). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Missions")
	TArray<TObjectPtr<UADMissionDefinition>> MissionDefinitions;

	/** Registers one definition at runtime (idempotent by MissionID). */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Missions")
	void RegisterMission(UADMissionDefinition* Definition);

	//~ State queries (UI/debug/save read these; they never drive the system) ---
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Missions")
	EADMissionState GetMissionState(FName MissionID) const;

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Missions")
	bool CanStartMission(FName MissionID) const;

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Missions")
	FName GetActiveMissionID() const;

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Missions")
	UADMissionRuntime* GetActiveRuntime() const { return ActiveRuntime; }

	/** Stable completed-ID list (future versioned save consumes this). */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Missions")
	TArray<FName> GetCompletedMissionIDs() const;

	/** Full save-compatible snapshot (stable IDs only, no object refs). */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Missions")
	TArray<FADMissionSaveData> GetSaveSnapshot() const;

	/** UI-facing snapshot of the active mission (empty ID when idle). */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Missions")
	FADMissionTelemetry GetActiveTelemetry() const;

	//~ Control ------------------------------------------------------------------
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Missions")
	bool StartMission(FName MissionID);

	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Missions")
	bool CancelActiveMission();

	/** Terminal -> Available -> Active, when the definition allows restarts. */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Missions")
	bool RestartMission(FName MissionID);

	/** Re-evaluates Locked <-> Available from prerequisites. */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Missions")
	void EvaluateAvailability();

	//~ Bridges (called by Gameplay glue, never by vehicles/traffic directly) ----
	/** Forwards player-vehicle damage into the active mission. */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Missions")
	void ReportPlayerDamage(float DamageAmount);

	/** Hands a live actor (e.g. a traffic vehicle) to a Follow/Collect objective. */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Missions")
	void SetObjectiveTarget(FName MissionID, FName ObjectiveID, AActor* TargetActor);

	/** Named gates for future reputation/vehicle/district prerequisites. */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Missions")
	void SetCustomFlag(FName FlagName, bool bValue);

	//~ Events (future UI subscribes; mission C++ never touches widgets) ---------
	UPROPERTY(BlueprintAssignable, Category = "ApexDrive|Missions")
	FADMissionStateChanged OnMissionStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "ApexDrive|Missions")
	FADMissionObjectiveUpdated OnObjectiveUpdated;

	UPROPERTY(BlueprintAssignable, Category = "ApexDrive|Missions")
	FADMissionRewardGranted OnMissionReward;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(EEndPlayReason::Type EndPlayReason) override;

private:
	/** Sets state through the controlled transition table (logs + broadcasts). */
	bool SetMissionState(FName MissionID, EADMissionState NewState);

	const UADMissionDefinition* FindDefinition(FName MissionID) const;

	bool EvaluatePrerequisites(const UADMissionDefinition* Definition) const;

	/** Runtime finished (success or failure): records, broadcasts, cleans up. */
	UFUNCTION()
	void HandleRuntimeFinished(FName MissionID, bool bSuccess, const FString& Reason);

	/** Runtime objective step: forwards to the UI-facing delegate. */
	UFUNCTION()
	void HandleObjectiveChanged(FName MissionID, FName ObjectiveID, EADMissionObjectiveState NewState);

	/** Registered definitions by stable MissionID. */
	UPROPERTY()
	TMap<FName, TObjectPtr<UADMissionDefinition>> MissionDefinitionsByID;

	/** Current state per MissionID. */
	UPROPERTY()
	TMap<FName, EADMissionState> MissionStates;

	/** Named extension gates (default false when absent). */
	UPROPERTY()
	TMap<FName, bool> CustomFlags;

	/** The single active runtime (null when idle). */
	UPROPERTY()
	TObjectPtr<UADMissionRuntime> ActiveRuntime = nullptr;

	/** Failure/cancel reason of the last finished run (debug/telemetry). */
	FString LastFinishReason;
};
