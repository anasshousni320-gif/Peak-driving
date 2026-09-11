// ADRoadGraph.h - Road network registry: nodes, segments, routes.
// Location: Source/ApexDrive/Traffic/ADRoadGraph.h
//
// Single graph actor per level. Nodes/segments register themselves on
// BeginPlay; the graph finalizes lazily on first query (BeginPlay order
// between actors is not guaranteed): it sorts registrations deterministically,
// assigns stable ids (1..N, deterministic per level layout), builds adjacency
// and validates topology. Stable ids + indirection keep the system
// save-compatible (Step 6 §30): nothing persists raw object pointers.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Containers/Map.h"
#include "Containers/Set.h"
#include "Math/RandomStream.h"
#include "ADTrafficTypes.h"
#include "ADRoadGraph.generated.h"

class AADRoadNode;
class AADRoadSegment;
class UWorld;

/** One step of a route: enter SegmentId traveling bAlongSpline, in ToLaneIndex. */
USTRUCT(BlueprintType)
struct FADRouteStep
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Traffic")
	FADRoadSegmentId SegmentId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Traffic")
	bool bAlongSpline = true;

	/** Lane to drive in on the segment. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Traffic")
	int32 LaneIndex = 0;

	bool IsValid() const { return SegmentId.IsValid(); }
};

/** Directed adjacency edge: from an exit node, enter a segment in a direction. */
USTRUCT()
struct FADOutgoingLink
{
	GENERATED_BODY()

	FADRoadSegmentId SegmentId;
	bool bAlongSpline = true;
	FADRoadNodeId ToNodeId; // node reached after traversing the segment
};

/** Turn classification at an intersection (right-hand traffic convention). */
UENUM(BlueprintType)
enum class EADTurnKind : uint8
{
	Straight,
	Right,
	Left,
	UTurn
};

/**
 * AADRoadGraph
 *
 * Owns road connectivity. Answers topology questions for the controller,
 * route solver and traffic manager; it never moves vehicles. Deterministic:
 * ids and route expansion are order-stable for identical level data.
 */
UCLASS()
class AADRoadGraph : public AActor
{
	GENERATED_BODY()

public:
	AADRoadGraph();

	/** Finds the level's graph (single instance expected; logs once if absent). */
	static AADRoadGraph* Get(const UWorld* World);

	//~ Registration (called by nodes/segments on BeginPlay) ---------------------
	void RegisterNode(AADRoadNode* Node);
	void RegisterSegment(AADRoadSegment* Segment);
	void UnregisterSegment(AADRoadSegment* Segment);
	void UnregisterNode(AADRoadNode* Node);

	//~ Lookups -------------------------------------------------------------------
	/** Node by stable id (null when unknown). */
	AADRoadNode* FindNode(const FADRoadNodeId& Id) const;

	/** Segment by stable id (null when unknown). */
	AADRoadSegment* FindSegment(const FADRoadSegmentId& Id) const;

	/** Registered segment count (debug/telemetry). */
	int32 GetSegmentCount() const { return Segments.Num(); }

	/** Registered node count (debug/telemetry). */
	int32 GetNodeCount() const { return Nodes.Num(); }

	/** Segments snapshot for debug drawing (unsorted registration order). */
	const TArray<TObjectPtr<AADRoadSegment>>& GetSegments() const { return Segments; }

	//~ Topology queries ------------------------------------------------------------
	/**
	 * Outgoing links from the exit node of (segment, direction). Excludes
	 * U-turns (re-entering the same segment against its travel direction).
	 */
	void GetOutgoingLinks(const FADRoadSegmentId& FromSegment, bool bFromAlong, TArray<FADOutgoingLink>& OutLinks) const;

	/** Classifies a turn from the incoming to the outgoing travel direction (XY). */
	static EADTurnKind ClassifyTurn(const FVector& IncomingDir, const FVector& OutgoingDir);

	/**
	 * Deterministic lane mapping for a turn (right-hand traffic):
	 * Straight/Right keep the lane index (nearest lane); Left mirrors it
	 * (outermost lane of the outgoing direction).
	 */
	static int32 MapLaneForTurn(EADTurnKind Turn, int32 FromLaneIndex, int32 OutgoingLaneCount);

	//~ Routing -----------------------------------------------------------------------
	/**
	 * BFS route over (segment, direction) states. Deterministic (sorted
	 * expansion). Returns false when unreachable or longer than MaxSteps.
	 * Step 6 uses BFS - small networks, correctness and determinism first.
	 */
	bool FindRoute(const FADRoadSegmentId& StartSegment, bool bStartAlong,
		const FADRoadSegmentId& GoalSegment, bool bGoalAlong,
		int32 MaxSteps, TArray<FADRouteStep>& OutRoute) const;

	/** Random next step from (segment, direction) using the provided stream. */
	bool PickRandomNext(const FADRoadSegmentId& FromSegment, bool bFromAlong, FRandomStream& Rng, FADRouteStep& OutStep) const;

	//~ Spatial queries ------------------------------------------------------------------
	/**
	 * Nearest segment lane to a world point within MaxRadiusCM. Outputs the
	 * segment, direction with the smaller |lateral offset|, S and lateral.
	 */
	bool FindNearestSegment(const FVector& Point, float MaxRadiusCM,
		FADRoadSegmentId& OutSegment, bool& OutAlong, float& OutS, float& OutLateralCM) const;

private:
	/** Sorts registrations, assigns stable ids and builds adjacency once. */
	void EnsureFinalized() const;
	void BuildAdjacency();

	/** All segments enterable from one node (helper for adjacency + queries). */
	void CollectLinksForNode(const AADRoadNode* Node, TArray<FADOutgoingLink>& OutLinks) const;

	//~ Data (finalized) -----------------------------------------------------------------
	UPROPERTY()
	TArray<TObjectPtr<AADRoadNode>> Nodes;

	UPROPERTY()
	TArray<TObjectPtr<AADRoadSegment>> Segments;

	TMap<int32, TObjectPtr<AADRoadNode>> NodeById;
	TMap<int32, TObjectPtr<AADRoadSegment>> SegmentById;

	/** Exit node id -> outgoing links. */
	TMap<int32, TArray<FADOutgoingLink>> LinksByExitNodeId;

	mutable bool bFinalized = false;
};
