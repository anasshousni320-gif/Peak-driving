// ADGraphRouteProvider.cpp - Implementation of AADGraphRouteProvider.
// Location: Source/ApexDrive/Gameplay/ADGraphRouteProvider.cpp
#include "Gameplay/ADGraphRouteProvider.h"

#include "ApexDrive.h" // LogApexDrive
#include "Traffic/ADRoadGraph.h"
#include "Traffic/ADRoadSegment.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	/** BFS budget for police/event routes (small networks, Step 6 default). */
	constexpr int32 ADRouteMaxSteps = 12;
	/** Radius for snapping arbitrary points onto the graph (cm). */
	constexpr float ADGraphSnapRadiusCM = 5000.0f;
}

AADGraphRouteProvider* AADGraphRouteProvider::Get(const UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}
	return Cast<AADGraphRouteProvider>(UGameplayStatics::GetActorOfClass(World, AADGraphRouteProvider::StaticClass()));
}

bool AADGraphRouteProvider::GetPatrolPoint(const FVector& NearLocation, float RadiusCM, FVector& OutPoint) const
{
	const AADRoadGraph* Graph = AADRoadGraph::Get(GetWorld());
	if (!Graph)
	{
		return false;
	}
	FADRoadSegmentId SegmentId;
	bool bAlong = true;
	float S = 0.0f;
	float LateralCM = 0.0f;
	if (!Graph->FindNearestSegment(NearLocation, FMath::Max(RadiusCM, 1.0f), SegmentId, bAlong, S, LateralCM))
	{
		return false;
	}
	AADRoadSegment* Segment = Graph->FindSegment(SegmentId);
	if (!IsValid(Segment))
	{
		return false;
	}
	const int32 LaneCount = Segment->GetLaneCount(bAlong);
	if (LaneCount <= 0)
	{
		return false;
	}
	FADLane Lane;
	if (!Segment->GetLane(bAlong, FMath::RandRange(0, LaneCount - 1), Lane))
	{
		return false;
	}
	const float Length = Segment->GetSplineLengthCM();
	OutPoint = Segment->GetLanePosition(Lane, FMath::Clamp(S + FMath::RandRange(-2000.0f, 2000.0f), 0.0f, Length));
	return true;
}

bool AADGraphRouteProvider::FindRoutePoints(const FVector& From, const FVector& To, TArray<FVector>& OutPoints) const
{
	OutPoints.Reset();
	const AADRoadGraph* Graph = AADRoadGraph::Get(GetWorld());
	if (!Graph)
	{
		OutPoints.Add(To);
		return true;
	}

	FADRoadSegmentId StartId, GoalId;
	bool bStartAlong = true, bGoalAlong = true;
	float StartS = 0.0f, StartLat = 0.0f, GoalS = 0.0f, GoalLat = 0.0f;
	if (!Graph->FindNearestSegment(From, ADGraphSnapRadiusCM, StartId, bStartAlong, StartS, StartLat)
		|| !Graph->FindNearestSegment(To, ADGraphSnapRadiusCM, GoalId, bGoalAlong, GoalS, GoalLat))
	{
		OutPoints.Add(To);
		return true;
	}

	TArray<FADRouteStep> Route;
	if (!Graph->FindRoute(StartId, bStartAlong, GoalId, bGoalAlong, ADRouteMaxSteps, Route))
	{
		OutPoints.Add(To);
		return true;
	}

	for (const FADRouteStep& Step : Route)
	{
		AADRoadSegment* Segment = Graph->FindSegment(Step.SegmentId);
		if (!IsValid(Segment))
		{
			continue;
		}
		const int32 LaneCount = Segment->GetLaneCount(Step.bAlongSpline);
		if (LaneCount <= 0)
		{
			continue;
		}
		FADLane Lane;
		if (Segment->GetLane(Step.bAlongSpline, FMath::Clamp(Step.LaneIndex, 0, LaneCount - 1), Lane))
		{
			OutPoints.Add(Segment->GetLanePosition(Lane, Segment->GetSplineLengthCM() * 0.5f));
		}
	}
	OutPoints.Add(To);
	return OutPoints.Num() > 0;
}
