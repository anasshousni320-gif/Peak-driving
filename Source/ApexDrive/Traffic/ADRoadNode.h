// ADRoadNode.h - Connection point in the road network.
// Location: Source/ApexDrive/Traffic/ADRoadNode.h
//
// Nodes anchor segments at their ends. An intersection is a node flagged
// bIsIntersection (optionally sharing an IntersectionId so a multi-node
// junction - e.g. a wide crossroad - counts as one logical intersection).
// The road graph assigns the stable id and fills the connected-segment list.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ADTrafficTypes.h"
#include "ADRoadNode.generated.h"

/**
 * AADRoadNode
 *
 * Connection point in the road graph. Position + topology only; the
 * AADTrafficIntersection actor (signal logic) is optional and separate.
 */
UCLASS()
class AADRoadNode : public AActor
{
	GENERATED_BODY()

public:
	AADRoadNode();

	//~ Topology (filled/owned by the road graph) ---------------------------------
	/** Stable id assigned by the road graph at registration (0 = unregistered). */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "ApexDrive|Traffic|Graph")
	FADRoadNodeId NodeId;

	/** Segments referencing this node as start or end (graph-maintained). */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "ApexDrive|Traffic|Graph")
	TArray<TObjectPtr<AADRoadSegment>> ConnectedSegments;

	//~ Configuration ----------------------------------------------------------
	/** True when this node is an intersection (lights/turns live here). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Intersection")
	bool bIsIntersection = false;

	/** Logical intersection id: nodes sharing a nonzero id form ONE junction. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Intersection", meta = (ClampMin = "0"))
	int32 IntersectionId = 0;

	/** World position helper (actor location is the node position). */
	FVector GetNodePosition() const;
};
