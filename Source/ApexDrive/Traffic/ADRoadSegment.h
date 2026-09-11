// ADRoadSegment.h - One drivable road section between two road nodes.
// Location: Source/ApexDrive/Traffic/ADRoadSegment.h
//
// A segment owns its road geometry as a center spline plus lane layout
// (counts per direction + width). Lanes are DERIVED from that layout - no
// per-lane spline actors (Step 6 §9: reusable representation, not one
// hardcoded spline per vehicle). The road graph assigns the stable id and
// registers topology (nodes, adjacency).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Components/SplineComponent.h"
#include "ADTrafficTypes.h"
#include "ADRoadSegment.generated.h"

/**
 * AADRoadSegment
 *
 * Drivable section between two nodes (StartNode -> EndNode following the
 * spline direction). Pure geometry + topology data; it never moves traffic.
 * Placed in the level by a designer (or future generation tool), registered
 * by AADRoadGraph on BeginPlay.
 */
UCLASS()
class AADRoadSegment : public AActor
{
	GENERATED_BODY()

public:
	AADRoadSegment();

	//~ AActor interface
	// (No Tick: pure geometry/topology data. No OnConstruction: lanes are
	// derived on demand from the spline + layout, never cached.)

	//~ Topology (filled/owned by the road graph; stable ids only) -------------
	/** Stable id assigned by the road graph at registration (0 = unregistered). */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "ApexDrive|Traffic|Graph")
	FADRoadSegmentId SegmentId;

	/** Node the spline starts from. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Graph")
	TObjectPtr<class AADRoadNode> StartNode = nullptr;

	/** Node the spline ends at. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Graph")
	TObjectPtr<class AADRoadNode> EndNode = nullptr;

	//~ Road configuration (designer-authored) -----------------------------------
	/** Lanes per direction (1 = one lane each way on a two-way road). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Road", meta = (ClampMin = "1", ClampMax = "4"))
	int32 LanesPerDirection = 1;

	/** True = two-way (lanes in both directions); false = one-way along the spline. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Road")
	bool bTwoWay = true;

	/** Width of one lane in cm (driving lanes only, no shoulders). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Road", meta = (ClampMin = "150.0", ClampMax = "800.0"))
	float LaneWidthCM = 350.0f;

	/** Segment speed limit in km/h (lanes may narrow it, never widen it). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Road", meta = (ClampMin = "5.0", ClampMax = "200.0"))
	float SpeedLimitKMH = 50.0f;

	/** District label for future partitioning/filtering (free-form, stable text). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Road")
	FName District = NAME_None;

	/** Vehicle categories allowed here (empty = all); informational for future filtering. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Traffic|Road")
	TArray<FName> AllowedVehicleTags;

	//~ Derived lane helpers (pure math; const) ------------------------------------
	/** Number of lanes for a direction (bAlongSpline true = spline direction). */
	int32 GetLaneCount(bool bAlongSpline) const;

	/** Effective speed limit for a lane in cm/s (lane override < segment limit). */
	float GetLaneSpeedLimitCMs(const FADLane& Lane) const;

	/** Resolves a lane descriptor by index+direction; invalid index returns false. */
	bool GetLane(bool bAlongSpline, int32 LaneIndex, FADLane& OutLane) const;

	/** World position of a lane at spline distance S (cm from the spline start). */
	FVector GetLanePosition(const FADLane& Lane, float S) const;

	/** World direction (unit) of a lane at spline distance S. */
	FVector GetLaneDirection(const FADLane& Lane, float S) const;

	/** Lane transform (position + yaw-only rotation along the lane) at S. */
	FTransform GetLaneTransform(const FADLane& Lane, float S) const;

	/** Approximate lane length in cm (spline length; lanes share the centerline). */
	float GetSplineLengthCM() const;

	/** Projects a world point onto the spline; outputs S (cm) and the lateral offset (cm). */
	void ProjectPointToSpline(const FVector& WorldPoint, float& OutS, float& OutLateralOffsetCM) const;

	/** True when the input actor is registered as this segment's node. */
	bool HasNode(const class AADRoadNode* Node) const;

	/** The spline component (const accessor for debug/manager queries). */
	const USplineComponent* GetSpline() const { return CenterSpline; }

	/** Best-aligned lateral offset for a direction's lane set (positive = spline-right). */
	float GetLaneCenterOffset(bool bAlongSpline, int32 LaneIndex) const;

private:
	/** Road centerline. Designer shapes it; the component recomputes lanes. */
	UPROPERTY(VisibleAnywhere, Category = "ApexDrive|Traffic|Road")
	TObjectPtr<USplineComponent> CenterSpline = nullptr;
};
