// ADPoliceRouteProvider.h - Core-owned route-query contract for police/events.
// Location: Source/ApexDrive/Core/ADPoliceRouteProvider.h
//
// Police and dynamic events need road-network waypoints but must not include
// Traffic/ headers (ProjectArchitecture 1/4). The Gameplay glue implements
// this interface on top of AADRoadGraph; police code depends only on it.
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "ADPoliceRouteProvider.generated.h"

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UADPoliceRouteProvider : public UInterface
{
	GENERATED_BODY()
};

class IADPoliceRouteProvider
{
	GENERATED_BODY()

public:
	/** A drivable point near NearLocation (lane-snapped when a graph exists). */
	virtual bool GetPatrolPoint(const FVector& NearLocation, float RadiusCM, FVector& OutPoint) const = 0;

	/** Waypoints From -> To along the road network (straight line fallback). */
	virtual bool FindRoutePoints(const FVector& From, const FVector& To, TArray<FVector>& OutPoints) const = 0;
};
