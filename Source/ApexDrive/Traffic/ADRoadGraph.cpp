// ADRoadGraph.cpp - Implementation of AADRoadGraph.
// Location: Source/ApexDrive/Traffic/ADRoadGraph.cpp
#include "Traffic/ADRoadGraph.h"

#include "Traffic/ADRoadNode.h"
#include "Traffic/ADRoadSegment.h"
#include "ApexDrive.h" // LogADTraffic

AADRoadGraph* AADRoadGraph::Get(const UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}
	// Single graph per level by convention; OwnedActors iteration is stable
	// enough for lookup, and Get() callers treat null as "no traffic".
	for (TObjectIterator<AADRoadGraph> It; It; ++It)
	{
		if (It->GetWorld() == World)
		{
			return *It;
		}
	}
	return nullptr;
}

AADRoadGraph::AADRoadGraph()
{
	PrimaryActorTick.bCanEverTick = false;
}

void AADRoadGraph::RegisterNode(AADRoadNode* Node)
{
	if (Node)
	{
		Nodes.AddUnique(Node);
		bFinalized = false; // topology changed: refinalize on next query
	}
}

void AADRoadGraph::RegisterSegment(AADRoadSegment* Segment)
{
	if (Segment)
	{
		Segments.AddUnique(Segment);
		bFinalized = false;
	}
}

void AADRoadGraph::UnregisterSegment(AADRoadSegment* Segment)
{
	if (Segment)
	{
		Segments.Remove(Segment);
		bFinalized = false;
	}
}

void AADRoadGraph::UnregisterNode(AADRoadNode* Node)
{
	if (Node)
	{
		Nodes.Remove(Node);
		bFinalized = false;
	}
}

void AADRoadGraph::EnsureFinalized() const
{
	if (bFinalized)
	{
		return;
	}
	// Const + lazy: BeginPlay order is not guaranteed, so the graph builds
	// on first use instead of in BeginPlay. Ids/topology are derived data.
	bFinalized = true;

	// Deterministic order: sort by stable instance id so identical level data
	// always produces identical id assignment (Step 6 §11 determinism).
	Nodes.Sort([](const TObjectPtr<AADRoadNode>& A, const TObjectPtr<AADRoadNode>& B)
	{
		if (A && B)
		{
			return A->GetUniqueID() < B->GetUniqueID();
		}
		return B != nullptr; // nulls last
	});
	Segments.Sort([](const TObjectPtr<AADRoadSegment>& A, const TObjectPtr<AADRoadSegment>& B)
	{
		if (A && B)
		{
			return A->GetUniqueID() < B->GetUniqueID();
		}
		return B != nullptr;
	});

	// Stable ids: 1..N in sorted order. 0 stays invalid.
	NodeById.Reset();
	SegmentById.Reset();
	int32 NextNodeId = 1;
	for (const TObjectPtr<AADRoadNode>& Node : Nodes)
	{
		if (Node)
		{
			Node->NodeId.Id = NextNodeId++;
			NodeById.Add(Node->NodeId.Id, Node);
		}
	}
	int32 NextSegmentId = 1;
	for (const TObjectPtr<AADRoadSegment>& Segment : Segments)
	{
		if (Segment)
		{
			Segment->SegmentId.Id = NextSegmentId++;
			SegmentById.Add(Segment->SegmentId.Id, Segment);
		}
	}

	BuildAdjacency();

	UE_LOG(LogADTraffic, Log, TEXT("Road graph finalized: %d nodes, %d segments."),
		NodeById.Num(), SegmentById.Num());
}

void AADRoadGraph::BuildAdjacency()
{
	LinksByExitNodeId.Reset();
	for (const TObjectPtr<AADRoadSegment>& Segment : Segments)
	{
		if (!Segment)
		{
			continue;
		}
		auto AddLinksFor = [this, Segment](AADRoadNode* ExitNode, bool bAlong)
		{
			if (ExitNode)
			{
				FADOutgoingLink Link;
				Link.SegmentId = Segment->SegmentId;
				Link.bAlongSpline = bAlong;
				Link.ToNodeId = (bAlong ? Segment->EndNode : Segment->StartNode)
					? (bAlong ? Segment->EndNode->NodeId : Segment->StartNode->NodeId)
					: FADRoadNodeId();
				LinksByExitNodeId.FindOrAdd(ExitNode->NodeId.Id).Add(Link);
			}
		};

		// Exiting at the end node continues along; exiting at the start node
		// travels against the spline.
		if (Segment->EndNode)
		{
			AddLinksFor(Segment->EndNode, true);
		}
		if (Segment->StartNode)
		{
			AddLinksFor(Segment->StartNode, false);
		}
	}
}

AADRoadNode* AADRoadGraph::FindNode(const FADRoadNodeId& Id) const
{
	EnsureFinalized();
	const TObjectPtr<AADRoadNode>* Found = NodeById.Find(Id.Id);
	return Found ? Found->Get() : nullptr;
}

AADRoadSegment* AADRoadGraph::FindSegment(const FADRoadSegmentId& Id) const
{
	EnsureFinalized();
	const TObjectPtr<AADRoadSegment>* Found = SegmentById.Find(Id.Id);
	return Found ? Found->Get() : nullptr;
}

void AADRoadGraph::CollectLinksForNode(const AADRoadNode* Node, TArray<FADOutgoingLink>& OutLinks) const
{
	OutLinks.Reset();
	if (!Node)
	{
		return;
	}
	if (const TArray<FADOutgoingLink>* Links = LinksByExitNodeId.Find(Node->NodeId.Id))
	{
		OutLinks = *Links;
	}
}

void AADRoadGraph::GetOutgoingLinks(const FADRoadSegmentId& FromSegment, bool bFromAlong, TArray<FADOutgoingLink>& OutLinks) const
{
	OutLinks.Reset();
	EnsureFinalized();

	const AADRoadSegment* Segment = FindSegment(FromSegment);
	AADRoadNode* ExitNode = nullptr;
	if (Segment)
	{
		ExitNode = bFromAlong ? Segment->EndNode.Get() : Segment->StartNode.Get();
	}
	CollectLinksForNode(ExitNode, OutLinks);

	// U-turn exclusion: re-entering the same segment against the travel
	// direction is not a valid turn at Step 6 (documented limitation).
	for (int32 i = OutLinks.Num() - 1; i >= 0; --i)
	{
		if (OutLinks[i].SegmentId == FromSegment && OutLinks[i].bAlongSpline != bFromAlong)
		{
			OutLinks.RemoveAtSwap(i);
		}
	}
}

EADTurnKind AADRoadGraph::ClassifyTurn(const FVector& IncomingDir, const FVector& OutgoingDir)
{
	const FVector2D In2D(IncomingDir.X, IncomingDir.Y);
	const FVector2D Out2D(OutgoingDir.X, OutgoingDir.Y);
	if (In2D.IsNearlyZero() || Out2D.IsNearlyZero())
	{
		return EADTurnKind::Straight;
	}

	const float Dot = FVector2D::DotProduct(In2D.GetSafeNormal(), Out2D.GetSafeNormal());
	const float Cross = In2D.X * Out2D.Y - In2D.Y * Out2D.X; // >0: outgoing is left of incoming

	if (Dot >= 0.5f)
	{
		return EADTurnKind::Straight;
	}
	if (Dot <= -0.5f)
	{
		return EADTurnKind::UTurn;
	}
	return (Cross > 0.0f) ? EADTurnKind::Left : EADTurnKind::Right;
}

int32 AADRoadGraph::MapLaneForTurn(EADTurnKind Turn, int32 FromLaneIndex, int32 OutgoingLaneCount)
{
	const int32 SafeCount = FMath::Max(OutgoingLaneCount, 1);
	switch (Turn)
	{
	case EADTurnKind::Left:
		// Left turns go from the outermost incoming lane to the outermost
		// outgoing lane (mirror of the index).
		return FMath::Clamp(SafeCount - 1 - FromLaneIndex, 0, SafeCount - 1);
	case EADTurnKind::Straight:
	case EADTurnKind::Right:
	case EADTurnKind::UTurn:
	default:
		return FMath::Clamp(FromLaneIndex, 0, SafeCount - 1);
	}
}

bool AADRoadGraph::FindRoute(const FADRoadSegmentId& StartSegment, bool bStartAlong,
	const FADRoadSegmentId& GoalSegment, bool bGoalAlong,
	int32 MaxSteps, TArray<FADRouteStep>& OutRoute) const
{
	OutRoute.Reset();
	EnsureFinalized();

	if (!SegmentById.Contains(StartSegment.Id) || !SegmentById.Contains(GoalSegment.Id))
	{
		return false;
	}

	struct FRouteState
	{
		FADRoadSegmentId SegmentId;
		bool bAlong = true;
		int32 LaneIndex = 0;
		int32 ParentIndex = -1;
		int32 Depth = 0;
	};

	TArray<FRouteState> Visited;
	Visited.Reserve(64);

	TSet<FString> Seen; // "SegmentId:Dir" keys; network is tiny at Step 6
	auto MakeKey = [](const FADRoadSegmentId& Seg, bool bAlong)
	{
		return FString::Printf(TEXT("%d:%d"), Seg.Id, bAlong ? 1 : 0);
	};

	FRouteState Root;
	Root.SegmentId = StartSegment;
	Root.bAlong = bStartAlong;
	Root.Depth = 0;
	Visited.Add(Root);
	Seen.Add(MakeKey(StartSegment, bStartAlong));

	// The route records lane transitions only when a turn occurs; straight
	// continuation keeps the lane index. LaneIndex of a state = lane entered on.
	for (int32 Head = 0; Head < Visited.Num(); ++Head)
	{
		const FRouteState Current = Visited[Head];

		// Goal test: on the goal segment traveling the requested direction.
		if (Current.SegmentId == GoalSegment && Current.bAlong == bGoalAlong)
		{
			// Reconstruct.
			TArray<FRouteStep> Reversed;
			int32 Index = Head;
			while (Index >= 0)
			{
				const FRouteState& State = Visited[Index];
				FADRouteStep Step;
				Step.SegmentId = State.SegmentId;
				Step.bAlongSpline = State.bAlong;
				Step.LaneIndex = State.LaneIndex;
				Reversed.Add(Step);
				Index = State.ParentIndex;
			}
			OutRoute.Reserve(Reversed.Num());
			for (int32 i = Reversed.Num() - 1; i >= 0; --i)
			{
				OutRoute.Add(Reversed[i]);
			}
			return true;
		}

		if (Current.Depth >= MaxSteps)
		{
			continue;
		}

		TArray<FADOutgoingLink> Links;
		GetOutgoingLinks(Current.SegmentId, Current.bAlong, Links);

		// Deterministic expansion: order by (segment id, direction).
		Links.Sort([](const FADOutgoingLink& A, const FADOutgoingLink& B)
		{
			if (A.SegmentId.Id != B.SegmentId.Id)
			{
				return A.SegmentId.Id < B.SegmentId.Id;
			}
			return A.bAlongSpline < B.bAlongSpline;
		});

		for (const FADOutgoingLink& Link : Links)
		{
			const FString Key = MakeKey(Link.SegmentId, Link.bAlongSpline);
			if (Seen.Contains(Key))
			{
				continue;
			}

			FRouteState Next;
			Next.SegmentId = Link.SegmentId;
			Next.bAlong = Link.bAlongSpline;
			Next.ParentIndex = Head;
			Next.Depth = Current.Depth + 1;

			// Lane choice on entry: classify the turn from the incoming to the
			// outgoing lane direction, then map lanes (right-hand traffic).
			Next.LaneIndex = 0;
			const AADRoadSegment* InSeg = FindSegment(Current.SegmentId);
			const AADRoadSegment* OutSeg = FindSegment(Link.SegmentId);
			if (InSeg && OutSeg)
			{
				const float InS = Current.bAlong ? InSeg->GetSplineLengthCM() : 0.0f;
				const float OutS = Link.bAlongSpline ? 0.0f : OutSeg->GetSplineLengthCM();
				FADLane InLane, OutLane;
				const FVector InDir = InSeg->GetLane(Current.bAlong, FMath::Max(Current.LaneIndex, 0), InLane)
					? InSeg->GetLaneDirection(InLane, InS)
					: FVector::ForwardVector;
				const FVector OutDir = OutSeg->GetLaneDirection(
					OutSeg->GetLane(Link.bAlongSpline, 0, OutLane) ? OutLane : InLane, OutS);
				const EADTurnKind Turn = ClassifyTurn(InDir, OutDir);
				const int32 OutLaneCount = OutSeg->GetLaneCount(Link.bAlongSpline);
				Next.LaneIndex = MapLaneForTurn(Turn, FMath::Max(Current.LaneIndex, 0), OutLaneCount);
			}

			Visited.Add(Next);
			Seen.Add(Key);
		}
	}

	return false; // unreachable within MaxSteps
}

bool AADRoadGraph::PickRandomNext(const FADRoadSegmentId& FromSegment, bool bFromAlong, FRandomStream& Rng, FADRouteStep& OutStep) const
{
	TArray<FADOutgoingLink> Links;
	GetOutgoingLinks(FromSegment, bFromAlong, Links);
	if (Links.Num() == 0)
	{
		return false;
	}

	// Deterministic for a given seed: sort candidates, then pick by Rng.
	Links.Sort([](const FADOutgoingLink& A, const FADOutgoingLink& B)
	{
		if (A.SegmentId.Id != B.SegmentId.Id)
		{
			return A.SegmentId.Id < B.SegmentId.Id;
		}
		return A.bAlongSpline < B.bAlongSpline;
	});

	const FADOutgoingLink& Link = Links[Rng.RandRange(0, Links.Num() - 1)];
	const AADRoadSegment* Segment = FindSegment(Link.SegmentId);
	if (!Segment)
	{
		return false;
	}

	OutStep.SegmentId = Link.SegmentId;
	OutStep.bAlongSpline = Link.bAlongSpline;
	OutStep.LaneIndex = 0; // controllers refine the lane on entry via turn mapping
	return true;
}
