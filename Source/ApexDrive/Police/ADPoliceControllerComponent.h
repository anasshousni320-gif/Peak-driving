// ADPoliceControllerComponent.h - Per-unit police driving brain.
// Location: Source/ApexDrive/Police/ADPoliceControllerComponent.h
//
// Attached to police pawns by AADPoliceManager at spawn time (police pawns
// are ordinary AADVehicle children; this component is the police equivalent
// of the traffic controller). Decides WHERE to go and HOW FAST; actuation
// goes through Core IADTrafficControllable only. Road waypoints come from
// the Core IADPoliceRouteProvider (Gameplay implements it on the road graph),
// so this file never includes Traffic/ or Vehicles/ headers.
//
// Cadence: movement ticks at ~7 Hz (TickInterval); the manager polls
// SensePlayer() on its own 0.5 s tick, so detection costs one branch here.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Police/ADPoliceTypes.h"
#include "ADPoliceControllerComponent.generated.h"

class APawn;
class IADPoliceRouteProvider;
class IADTrafficControllable;
class UADPoliceConfigDataAsset;
struct FADTrafficCommand;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FADPoliceUnitEvent, class UADPoliceControllerComponent*, Controller);

/**
 * UADPoliceControllerComponent - state machine + driving for one police unit.
 * Patrol / Investigate / Pursuit / Search / Returning. No mission logic, no UI.
 */
UCLASS(ClassGroup = (ApexDrive), meta = (BlueprintSpawnableComponent))
class UADPoliceControllerComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UADPoliceControllerComponent();

	//~ UActorComponent interface
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Manager wiring (route provider may be null: free-space fallback). */
	void Configure(const UADPoliceConfigDataAsset* InConfig, IADPoliceRouteProvider* InProvider);

	void AssignPatrol();
	void InvestigateAt(const FVector& Location);
	void Pursue(APawn* Target);
	void SearchAt(const FVector& Location);
	void ReturnToPatrol();
	void Deactivate();

	EADPoliceState GetPoliceState() const { return PoliceState; }
	APawn* GetTarget() const { return TargetPawn.Get(); }

	/** Distance-only sight check (called by the manager with the player pawn). */
	bool SensePlayer(APawn* PlayerPawn) const;

	/** Fired when the pursuit target exceeds LoseSightRadius. */
	UPROPERTY(BlueprintAssignable, Category = "ApexDrive|Police")
	FADPoliceUnitEvent OnTargetLost;

	/** Fired once when the player first enters sight (manager adds heat). */
	UPROPERTY(BlueprintAssignable, Category = "ApexDrive|Police")
	FADPoliceUnitEvent OnSpottedPlayer;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(EEndPlayReason::Type EndPlayReason) override;

private:
	//~ Movement -------------------------------------------------------------------
	void UpdateMovement(float DeltaSeconds);
	void DriveToward(const FVector& Point, float MaxKMH, float ArriveRadiusCM);
	void IssueStop();

	/** Signed steering -1..1 toward a world point (2D pure-pursuit style). */
	float ComputeSteering(const FVector& Point) const;

	IADTrafficControllable* GetControllable() const;

	bool SetState(EADPoliceState NewState);

	/** Next patrol waypoint (provider lane point, else ring offset fallback). */
	void PickPatrolPoint();

	//~ Wiring -----------------------------------------------------------------------
	const UADPoliceConfigDataAsset* Config = nullptr;
	IADPoliceRouteProvider* RouteProvider = nullptr;

	EADPoliceState PoliceState = EADPoliceState::Inactive;

	TWeakObjectPtr<APawn> TargetPawn = nullptr;
	FVector FocusPoint = FVector::ZeroVector;
	bool bHasFocusPoint = false;

	float SearchElapsedSeconds = 0.0f;
	float SearchAngleRadians = 0.0f;
	bool bSpottedLatch = false;
};
