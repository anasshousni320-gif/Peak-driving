// ADGraphRouteProvider.h - Road-graph route queries for police/events.
// Location: Source/ApexDrive/Gameplay/ADGraphRouteProvider.h
//
// Gameplay glue (ProjectArchitecture 1/4): the one place allowed to know
// Traffic (road graph) and serve Core-interface consumers (police, events).
// Place one in any level with police or dynamic events.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/ADPoliceRouteProvider.h"
#include "ADGraphRouteProvider.generated.h"

/**
 * AADGraphRouteProvider - IADPoliceRouteProvider over AADRoadGraph.
 * Lane-snapped patrol points + BFS routes; straight-line fallback when the
 * graph is absent or the goal is unreachable.
 */
UCLASS()
class AADGraphRouteProvider : public AActor, public IADPoliceRouteProvider
{
	GENERATED_BODY()

public:
	/** Finds the level's provider (null when none placed). */
	static AADGraphRouteProvider* Get(const UWorld* World);

	//~ IADPoliceRouteProvider interface
	virtual bool GetPatrolPoint(const FVector& NearLocation, float RadiusCM, FVector& OutPoint) const override;
	virtual bool FindRoutePoints(const FVector& From, const FVector& To, TArray<FVector>& OutPoints) const override;
};
