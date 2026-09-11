// ADDynamicEvent.h - One live dynamic-event instance.
// Location: Source/ApexDrive/Police/ADDynamicEvent.h
//
// Spawned by ADEventManager from a FADEventDef. Owns its lifetime
// (duration -> Completed), optional road-blocking vehicles (registered with
// traffic perception through the Core registry interface), and debug drawing.
// Contains no police, mission or traffic logic.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Police/ADPoliceTypes.h"
#include "ADDynamicEvent.generated.h"

class IADExternalAgentRegistry;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FADEventFinished,
	FName, EventID, bool, bSuccess);

/**
 * AADDynamicEvent - roadblock / accident / emergency-response instance.
 * Cleanup is total: blockers unregistered + destroyed, then self-destroyed.
 */
UCLASS()
class AADDynamicEvent : public AActor
{
	GENERATED_BODY()

public:
	AADDynamicEvent();

	//~ AActor interface
	virtual void Tick(float DeltaSeconds) override;

	/** Starts the event (spawns blockers when configured). */
	bool Initialize(const FADEventDef& InDef, TSubclassOf<AActor> BlockerClass, IADExternalAgentRegistry* TrafficRegistry);

	/** Early finish (cleared by player / police); false when not running. */
	bool CompleteEvent();

	FADEventTelemetry BuildTelemetry() const;
	const FADEventDef& GetEventDef() const { return EventDef; }
	EADDynamicEventState GetEventState() const { return EventState; }

	UPROPERTY(BlueprintAssignable, Category = "ApexDrive|Police")
	FADEventFinished OnEventFinished;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(EEndPlayReason::Type EndPlayReason) override;

private:
	/** Spawns blocker vehicles across the event point (best effort). */
	void SpawnBlockers(TSubclassOf<AActor> BlockerClass);

	/** Unregisters + destroys blockers (idempotent). */
	void ClearBlockers();

	void Finish(bool bSuccess);

	FADEventDef EventDef;
	EADDynamicEventState EventState = EADDynamicEventState::Inactive;
	float ElapsedSeconds = 0.0f;

	UPROPERTY()
	TArray<TObjectPtr<AActor>> Blockers;

	IADExternalAgentRegistry* CachedRegistry = nullptr;
};
