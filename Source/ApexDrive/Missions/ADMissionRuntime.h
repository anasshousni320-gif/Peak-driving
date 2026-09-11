// ADMissionRuntime.h - Live state of one running mission.
// Location: Source/ApexDrive/Missions/ADMissionRuntime.h
//
// The definition (UADMissionDefinition) holds config; this object holds state:
// objective instances, sequence cursor, elapsed time, failure reason.
// Owned by AADMissionManager; never placed in a level.
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Missions/ADMissionTypes.h"
#include "ADMissionRuntime.generated.h"

class APawn;
class UADMissionDefinition;
class UADMissionObjective;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FADMissionObjectiveChanged,
	FName, MissionID, FName, ObjectiveID, EADMissionObjectiveState, NewState);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FADMissionRuntimeFinished,
	FName, MissionID, bool, bSuccess, const FString&, Reason);

/**
 * UADMissionRuntime - sequential objective execution for one mission run.
 *
 * Normal objectives run in definition order (one active at a time).
 * Constraint objectives (AvoidDamage, StayInsideArea) activate at start and
 * guard the whole run; the mission completes when every NORMAL objective is
 * Completed while no constraint has Failed. This keeps the Step 8 sequence
 * simple while leaving the door open for parallel objectives later.
 */
UCLASS()
class UADMissionRuntime : public UObject
{
	GENERATED_BODY()

public:
	/** Builds objective instances from the definition (no world needed). */
	bool Initialize(UADMissionDefinition* InDefinition);

	/** Activates constraints + the first normal objective. */
	void Start(UWorld* World);

	/** Advances timers and the active objective (null pawn safe). */
	void Update(float DeltaSeconds, APawn* PlayerPawn);

	/** Deactivates everything, keeps terminal state for telemetry. */
	void Stop();

	/** Cancels a running mission (Active -> deactivated, no completion). */
	void Cancel();

	/** Forwards damage to constraint objectives + accumulates the total. */
	void ReportDamage(float DamageAmount);

	/** Direct target injection for Follow/Collect objectives (traffic bridge). */
	void SetObjectiveTarget(FName ObjectiveID, AActor* TargetActor);

	bool IsRunning() const { return bRunning; }
	bool IsFinished() const { return bFinished; }
	bool bWasSuccessful() const { return bSuccess; }

	FName GetMissionID() const;
	UADMissionDefinition* GetDefinition() const { return Definition; }
	UADMissionObjective* GetActiveObjective() const;
	const TArray<UADMissionObjective*>& GetObjectives() const { return Objectives; }
	float GetElapsedSeconds() const { return ElapsedSeconds; }
	float GetRemainingSeconds() const;
	const FString& GetFailureReason() const { return FailureReason; }
	int32 GetActiveObjectiveIndex() const { return ActiveNormalIndex; }

	FADMissionTelemetry BuildTelemetry() const;

	UPROPERTY(BlueprintAssignable, Category = "ApexDrive|Missions")
	FADMissionObjectiveChanged OnObjectiveChanged;

	UPROPERTY(BlueprintAssignable, Category = "ApexDrive|Missions")
	FADMissionRuntimeFinished OnRuntimeFinished;

private:
	/** Activates the next pending normal objective; completes when none remain. */
	void AdvanceSequence(UWorld* World);

	void FinishSuccessfully();
	void FinishWithFailure(const FString& Reason);

	/** Checks constraints + the mission timer; true when a failure fired. */
	bool CheckGlobalFailure(APawn* PlayerPawn);

	UPROPERTY()
	TObjectPtr<UADMissionDefinition> Definition = nullptr;

	UPROPERTY()
	TArray<TObjectPtr<UADMissionObjective>> Objectives;

	/** Index into Objectives of the active NORMAL objective (-1 when none). */
	int32 ActiveNormalIndex = -1;

	float ElapsedSeconds = 0.0f;
	float AccumulatedDamage = 0.0f;

	bool bRunning = false;
	bool bFinished = false;
	bool bSuccess = false;
	FString FailureReason;

	UWorld* CachedWorld = nullptr;
};
