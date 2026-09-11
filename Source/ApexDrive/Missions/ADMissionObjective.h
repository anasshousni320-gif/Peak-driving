// ADMissionObjective.h - Reusable polymorphic objective framework.
// Location: Source/ApexDrive/Missions/ADMissionObjective.h
//
// Base class UADMissionObjective + the 8 Step 8 concrete objectives in this
// pair (small related classes; accepted file-organization exception).
// The manager drives them; they never complete missions directly - they only
// report their own state, and the runtime/manager decides.
//
// Layering: objectives observe the player through generic APawn APIs and the
// Core-owned IADTrafficControllable interface only. No Vehicles/, Traffic/
// or UI includes here (ProjectArchitecture 1/4).
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Missions/ADMissionTypes.h"
#include "ADMissionObjective.generated.h"

class APawn;
class AActor;

/**
 * UADMissionObjective - one live objective instance.
 *
 * Lifecycle: Initialize -> Activate -> Update* -> (Completed | Failed) ->
 * Deactivate. Reset returns to Inactive for mission restart.
 *
 * Constraint objectives (AvoidDamage, StayInsideArea) override
 * IsConstraintObjective() to return true: they guard the mission instead of
 * advancing the sequence, so the runtime completes around them.
 */
UCLASS(Blueprintable)
class UADMissionObjective : public UObject
{
	GENERATED_BODY()

public:
	/** Copies the definition (data only; safe to call without a world). */
	virtual void Initialize(const FADMissionObjectiveDef& InDef);

	/** Resolves cached targets (marker tags are looked up once, never per-frame). */
	virtual void Activate(UWorld* World);

	/** One throttled update from the mission manager (null pawn safe). */
	virtual void UpdateObjective(float DeltaSeconds, APawn* PlayerPawn);

	/** Stops updating; keeps the terminal state for telemetry. */
	virtual void Deactivate();

	/** Back to Inactive, progress cleared. */
	virtual void ResetObjective();

	/** Damage hook (only AvoidDamage acts on it; default ignores). */
	virtual void ReportDamage(float DamageAmount) {}

	/** Direct target injection (Follow/Collect override; default ignores).
	 *  Extension point for traffic integration: the manager can hand a live
	 *  traffic actor to a FollowVehicle objective without tag lookups. */
	virtual void SetTargetActor(AActor* InActor) {}

	/** True for guard-type objectives that never advance the sequence. */
	virtual bool IsConstraintObjective() const { return false; }

	EADMissionObjectiveState GetObjectiveState() const { return ObjectiveState; }
	float GetProgress01() const { return Progress01; }
	FName GetObjectiveID() const { return ObjectiveDef.ObjectiveID; }
	EADMissionObjectiveType GetObjectiveType() const { return ObjectiveDef.ObjectiveType; }
	const FString& GetStatusText() const { return StatusText; }

	/** Factory: creates the concrete instance for a definition (single switch). */
	static UADMissionObjective* CreateObjectiveForDef(const FADMissionObjectiveDef& Def, UObject* Outer);

	/** Player speed in km/h via the Core traffic interface, else pawn velocity. */
	static float GetPawnSpeedKMH(APawn* Pawn);

protected:
	/** Marks completed (no-op unless Active). */
	void CompleteObjective();

	/** Marks failed with a reason (no-op unless Active). */
	void FailObjective(const FString& Reason);

	/** Resolves Def.TargetLocation, overridden by TargetActorTag markers. */
	bool ResolveTargetLocation(UWorld* World, FVector& OutLocation) const;

	/** Finds any actor carrying the tag (markers first, then any actor). */
	static AActor* FindActorWithTag(UWorld* World, FName Tag);

	void SetProgress(float Value) { Progress01 = FMath::Clamp(Value, 0.0f, 1.0f); }
	void SetStatus(const FString& Text) { StatusText = Text; }

	/** Definition copy (config; never written back to the asset). */
	FADMissionObjectiveDef ObjectiveDef;

	EADMissionObjectiveState ObjectiveState = EADMissionObjectiveState::Inactive;
	float Progress01 = 0.0f;
	FString StatusText;

	/** Cached resolution of TargetActorTag (actors) or TargetLocation. */
	FVector CachedLocation = FVector::ZeroVector;
	bool bHasCachedLocation = false;
	TWeakObjectPtr<AActor> CachedTargetActor = nullptr;
};

/** Drive to a location (marker tag or fallback coordinates). */
UCLASS()
class UADDriveToObjective : public UADMissionObjective
{
	GENERATED_BODY()

public:
	virtual void Activate(UWorld* World) override;
	virtual void UpdateObjective(float DeltaSeconds, APawn* PlayerPawn) override;

private:
	float StartDistanceCM = -1.0f;
};

/** Reach a speed, optionally sustained for HoldTimeSeconds. */
UCLASS()
class UADReachSpeedObjective : public UADMissionObjective
{
	GENERATED_BODY()

public:
	virtual void UpdateObjective(float DeltaSeconds, APawn* PlayerPawn) override;
	virtual void ResetObjective() override;

private:
	float HoldElapsedSeconds = 0.0f;
};

/** Stay within RadiusCM of a target actor for DurationSeconds. */
UCLASS()
class UADFollowVehicleObjective : public UADMissionObjective
{
	GENERATED_BODY()

public:
	virtual void Activate(UWorld* World) override;
	virtual void UpdateObjective(float DeltaSeconds, APawn* PlayerPawn) override;
	virtual void ResetObjective() override;
	virtual void SetTargetActor(AActor* InActor) override;

private:
	float InsideElapsedSeconds = 0.0f;
	UWorld* CachedWorld = nullptr;
};

/** Constraint: fail when accumulated damage exceeds the budget. */
UCLASS()
class UADAvoidDamageObjective : public UADMissionObjective
{
	GENERATED_BODY()

public:
	virtual bool IsConstraintObjective() const override { return true; }
	virtual void Activate(UWorld* World) override;
	virtual void ReportDamage(float DamageAmount) override;
	virtual void ResetObjective() override;

private:
	float AccumulatedDamage = 0.0f;
};

/** Reach a location while possessing a (tagged) vehicle pawn. */
UCLASS()
class UADDeliverVehicleObjective : public UADMissionObjective
{
	GENERATED_BODY()

public:
	virtual void Activate(UWorld* World) override;
	virtual void UpdateObjective(float DeltaSeconds, APawn* PlayerPawn) override;
};

/** Constraint: fail when the player leaves the area. */
UCLASS()
class UADStayInsideAreaObjective : public UADMissionObjective
{
	GENERATED_BODY()

public:
	virtual bool IsConstraintObjective() const override { return true; }
	virtual void Activate(UWorld* World) override;
	virtual void UpdateObjective(float DeltaSeconds, APawn* PlayerPawn) override;
};

/** Remain (optionally inside an area) for DurationSeconds. */
UCLASS()
class UADWaitForTimeObjective : public UADMissionObjective
{
	GENERATED_BODY()

public:
	virtual void Activate(UWorld* World) override;
	virtual void UpdateObjective(float DeltaSeconds, APawn* PlayerPawn) override;
	virtual void ResetObjective() override;

private:
	float ElapsedSeconds = 0.0f;
};

/** Approach a target vehicle actor within RadiusCM. */
UCLASS()
class UADCollectVehicleObjective : public UADMissionObjective
{
	GENERATED_BODY()

public:
	virtual void Activate(UWorld* World) override;
	virtual void UpdateObjective(float DeltaSeconds, APawn* PlayerPawn) override;
	virtual void ResetObjective() override;
	virtual void SetTargetActor(AActor* InActor) override;

private:
	UWorld* CachedWorld = nullptr;
};
