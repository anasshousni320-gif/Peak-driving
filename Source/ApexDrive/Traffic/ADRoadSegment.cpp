// ADRoadSegment.cpp - Implementation of AADRoadSegment.
// Location: Source/ApexDrive/Traffic/ADRoadSegment.cpp
#include "Traffic/ADRoadSegment.h"

#include "Traffic/ADRoadNode.h"
#include "ApexDrive.h" // LogADTraffic

namespace
{
	/** km/h -> cm/s. */
	constexpr float KMH_TO_CMS = 100000.0f / 3600.0f;
}

AADRoadSegment::AADRoadSegment()
{
	PrimaryActorTick.bCanEverTick = false;

	CenterSpline = CreateDefaultSubobject<USplineComponent>(TEXT("CenterSpline"));
	SetRootComponent(CenterSpline);

	// Give newly placed segments a usable 20 m straight default.
	CenterSpline->ClearSplinePoints(false);
	CenterSpline->AddSplinePoint(FVector::ZeroVector, ESplineCoordinateSpace::Local, false);
	CenterSpline->AddSplinePoint(FVector(2000.0f, 0.0f, 0.0f), ESplineCoordinateSpace::Local, false);
	CenterSpline->UpdateSpline();
}

int32 AADRoadSegment::GetLaneCount(bool bAlongSpline) const
{
	if (bAlongSpline || bTwoWay)
	{
		return LanesPerDirection;
	}
	return 0; // one-way road queried against its direction: no drivable lanes
}

float AADRoadSegment::GetLaneCenterOffset(bool bAlongSpline, int32 LaneIndex) const
{
	// Lanes are counted from the road center; lane 0's center sits half a
	// lane width off the spline. Right-hand traffic: along-spline lanes are
	// on the spline's right (positive lateral offset), against-spline on the left.
	const float CenterDistance = (static_cast<float>(LaneIndex) + 0.5f) * LaneWidthCM;
	return bAlongSpline ? CenterDistance : -CenterDistance;
}

float AADRoadSegment::GetLaneSpeedLimitCMs(const FADLane& Lane) const
{
	const float SpeedKMH = (Lane.SpeedLimitKMH > 0.0f) ? Lane.SpeedLimitKMH : SpeedLimitKMH;
	return SpeedKMH * KMH_TO_CMS;
}

bool AADRoadSegment::GetLane(bool bAlongSpline, int32 LaneIndex, FADLane& OutLane) const
{
	if (LaneIndex < 0 || LaneIndex >= GetLaneCount(bAlongSpline))
	{
		return false;
	}
	OutLane.LaneIndex = LaneIndex;
	OutLane.bAlongSpline = bAlongSpline;
	OutLane.LateralOffsetCM = GetLaneCenterOffset(bAlongSpline, LaneIndex);
	OutLane.SpeedLimitKMH = 0.0f; // inherit the segment limit unless overridden
	return true;
}

FVector AADRoadSegment::GetLanePosition(const FADLane& Lane, float S) const
{
	if (!CenterSpline)
	{
		return GetActorLocation();
	}
	const float Length = CenterSpline->GetSplineLength();
	const float ClampedS = FMath::Clamp(S, 0.0f, Length);

	const FVector Center = CenterSpline->GetLocationAtDistanceAlongSpline(ClampedS, ESplineCoordinateSpace::World);
	const FVector Dir = CenterSpline->GetDirectionAtDistanceAlongSpline(ClampedS, ESplineCoordinateSpace::World);
	FVector Right = FVector::CrossProduct(FVector::UpVector, Dir).GetSafeNormal();
	if (!bAlongSpline)
	{
		Right = -Right; // opposite travel: lanes mirror to the other side
	}
	return Center + Right * Lane.LateralOffsetCM;
}

FVector AADRoadSegment::GetLaneDirection(const FADLane& Lane, float S) const
{
	if (!CenterSpline)
	{
		return GetActorForwardVector();
	}
	const float Length = CenterSpline->GetSplineLength();
	const float ClampedS = FMath::Clamp(S, 0.0f, Length);

	FVector Dir = CenterSpline->GetDirectionAtDistanceAlongSpline(ClampedS, ESplineCoordinateSpace::World);
	if (!bAlongSpline)
	{
		Dir = -Dir;
	}
	return Dir.GetSafeNormal();
}

FTransform AADRoadSegment::GetLaneTransform(const FADLane& Lane, float S) const
{
	const FVector Position = GetLanePosition(Lane, S);
	const FVector Dir = GetLaneDirection(Lane, S);
	const FRotator LaneRotation(0.0f, Dir.Rotation().Yaw, 0.0f); // yaw-only: keep vehicles upright
	return FTransform(LaneRotation, Position, FVector::OneVector);
}

float AADRoadSegment::GetSplineLengthCM() const
{
	return CenterSpline ? CenterSpline->GetSplineLength() : 0.0f;
}

void AADRoadSegment::ProjectPointToSpline(const FVector& WorldPoint, float& OutS, float& OutLateralCM) const
{
	OutS = 0.0f;
	OutLateralCM = 0.0f;
	if (!CenterSpline)
	{
		return;
	}

	const float InputKey = CenterSpline->FindInputKeyClosestToWorldLocation(WorldPoint);
	OutS = CenterSpline->GetDistanceAlongSplineAtSplineInputKey(InputKey);

	const FVector Closest = CenterSpline->FindLocationClosestToWorldLocation(WorldPoint, ESplineCoordinateSpace::World);
	const FVector Dir = CenterSpline->GetDirectionAtDistanceAlongSpline(OutS, ESplineCoordinateSpace::World);
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Dir).GetSafeNormal();

	// Horizontal (XY) lateral offset: roads may differ slightly in Z without
	// counting as "off the road".
	const FVector2D Delta2D(WorldPoint.X - Closest.X, WorldPoint.Y - Closest.Y);
	const FVector2D Right2D(Right.X, Right.Y);
	OutLateralCM = FVector2D::DotProduct(Delta2D, Right2D.GetSafeNormal());
}

bool AADRoadSegment::HasNode(const AADRoadNode* Node) const
{
	return Node != nullptr && (StartNode == Node || EndNode == Node);
}
