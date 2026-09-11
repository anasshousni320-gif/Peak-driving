// ADEventManager.h - Central dynamic-event coordinator.
// Location: Source/ApexDrive/Police/ADEventManager.h
//
// Owns the event catalogue (from the police config), distance-based spawn
// attempts on a slow tick, the active-event cap, and full cleanup. Spawns
// near the player via the Core route provider (lane-snapped placement).
// Never ticks per-frame: 1 Hz + interval-gated spawn attempts.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Police/ADPoliceTypes.h"
#include "ADEventManager.generated.h"

class AADDynamicEvent;
class IADExternalAgentRegistry;
class IADPoliceRouteProvider;
class UADPoliceConfigDataAsset;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FADEventStateChanged,
	FName, EventID, EADDynamicEventState, NewState, EADDynamicEventType, Type);

/**
 * ADEventManager - capped, distance-gated, self-cleaning event population.
 */
UCLASS()
class ADEventManager : public AActor
{
	GENERATED_BODY()

public:
	ADEventManager();

	//~ AActor interface
	virtual void Tick(float DeltaSeconds) override;

	/** Finds the level's manager (single instance expected). */
	static ADEventManager* Get(const UWorld* World);

	//~ Configuration -------------------------------------------------------------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Police")
	TObjectPtr<UADPoliceConfigDataAsset> PoliceConfig = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Police")
	bool bEventsEnabled = true;

	//~ Control --------------------------------------------------------------------
	/** Spawns one catalogue event at a location (manual/designer path). */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Police")
	bool SpawnEventAt(FName EventID, const FVector& Location);

	/** Completes + cleans one active event early. */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Police")
	bool ClearEvent(FName EventID);

	/** Completes + cleans everything (level reload / debug). */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Police")
	void ClearAllEvents();

	//~ Queries ----------------------------------------------------------------------
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Police")
	TArray<FADEventTelemetry> GetActiveEventTelemetry() const;

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Police")
	int32 GetActiveEventCount() const;

	UPROPERTY(BlueprintAssignable, Category = "ApexDrive|Police")
	FADEventStateChanged OnEventStateChanged;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(EEndPlayReason::Type EndPlayReason) override;

private:
	/** Interval-gated random spawn inside the player band. */
	void UpdateSpawning();

	const FADEventDef* PickEventDef() const;

	/** Lane-snapped point in the [Min,Max] player band (false = none). */
	bool PickSpawnLocation(FVector& OutLocation) const;

	UFUNCTION()
	void HandleEventFinished(FName EventID, bool bSuccess);

	UPROPERTY()
	TArray<TObjectPtr<AADDynamicEvent>> ActiveEvents;

	IADPoliceRouteProvider* RouteProvider = nullptr;
	IADExternalAgentRegistry* TrafficRegistry = nullptr;

	float TimeSinceCheckSeconds = 0.0f;
	int32 NextDefIndex = 0;
};
