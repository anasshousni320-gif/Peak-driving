// ADTrafficManager.cpp - Implementation of AADTrafficManager.
// Location: Source/ApexDrive/Traffic/ADTrafficManager.cpp
#include "Traffic/ADTrafficManager.h"

#include "Traffic/ADRoadGraph.h"
#include "Traffic/ADRoadSegment.h"
#include "Traffic/ADRoadNode.h"
#include "Traffic/ADTrafficControllerComponent.h"
#include "Traffic/ADTrafficConfigDataAsset.h"
#include "Traffic/AADTrafficIntersection.h"
#include "Core/ADTrafficControllable.h"
#include "Core/ADDeveloperSettings.h"
#include "ApexDrive.h" // LogADTraffic
#include "DrawDebugHelpers.h"
#include "Components/SplineComponent.h"
#include "Containers/Tuple.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"

namespace
{
	/** Clearance (cm) between a spawn point and any existing agent body. */
	constexpr float SPAWN_AGENT_CLEARANCE_CM = 600.0f;
}

AADTrafficManager::AADTrafficManager()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
}

AADTrafficManager* AADTrafficManager::Get(const UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}
	// Single manager per level by convention (like AADRoadGraph).
	for (TObjectIterator<AADTrafficManager> It; It; ++It)
	{
		if (It->GetWorld() == World)
		{
			return *It;
		}
	}
	return nullptr;
}

void AADTrafficManager::BeginPlay()
{
	Super::BeginPlay();

	SpawnRng.Initialize(FMath::Rand());

	UE_LOG(LogADTraffic, Log, TEXT("Traffic manager started (density %d, target %d, config %s)."),
		static_cast<int32>(Density), GetTargetVehicleCount(),
		TrafficConfig ? TEXT("assigned") : TEXT("<none>"));
}

void AADTrafficManager::RegisterExternalAgent(AActor* Agent)
{
	if (!IsValid(Agent))
	{
		return;
	}
	for (const TWeakObjectPtr<AActor>& Existing : ExternalAgents)
	{
		if (Existing.Get() == Agent)
		{
			return; // Idempotent.
		}
	}
	ExternalAgents.Add(Agent);
}

void AADTrafficManager::UnregisterExternalAgent(AActor* Agent)
{
	for (int32 Index = ExternalAgents.Num() - 1; Index >= 0; --Index)
	{
		AActor* Existing = ExternalAgents[Index].Get();
		if (!IsValid(Existing) || Existing == Agent)
		{
			ExternalAgents.RemoveAtSwap(Index);
		}
	}
}

int32 AADTrafficManager::GetTargetVehicleCount() const
{
	if (!TrafficConfig)
	{
		return 0;
	}

	int32 Target = 0;
	switch (Density)
	{
	case EADTrafficDensity::Low:
		Target = TrafficConfig->TargetVehiclesLow;
		break;
	case EADTrafficDensity::Medium:
		Target = TrafficConfig->TargetVehiclesMedium;
		break;
	case EADTrafficDensity::High:
		Target = TrafficConfig->TargetVehiclesHigh;
		break;
	}
	return FMath::Min(Target, TrafficConfig->MaxVehiclesHardCap);
}

void AADTrafficManager::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Debug drawing is a per-frame view; simulation updates are throttled.
#if !UE_BUILD_SHIPPING
	DrawDebugViews();
#endif

	if (!bTrafficEnabled || !TrafficConfig)
	{
		return;
	}

	TimeSinceUpdateSeconds += DeltaSeconds;
	if (TimeSinceUpdateSeconds < TrafficConfig->ManagerUpdateIntervalSeconds)
	{
		return;
	}
	TimeSinceUpdateSeconds = 0.0f;

	RebuildAgentViews();
	UpdateDespawning();
	UpdateSpawning();
	UpdateVehicleScheduling();

	Stats.ActiveVehicles = ActiveTraffic.Num();
	Stats.MaxVehicles = GetTargetVehicleCount();
}

bool AADTrafficManager::GetPlayerLocation(FVector& OutLocation) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
		if (Pawn)
		{
			OutLocation = Pawn->GetActorLocation();
			return true;
		}
	}
	return false;
}

void AADTrafficManager::RebuildAgentViews()
{
	AgentViews.Reset();
	AgentViews.Reserve(ActiveTraffic.Num() + ExternalAgents.Num() + 4);

	for (const FADTrafficEntry& Entry : ActiveTraffic)
	{
		AActor* Actor = Entry.Actor.Get();
		IADTrafficControllable* Controllable = Cast<IADTrafficControllable>(Actor);
		if (!Actor || !Controllable)
		{
			continue;
		}

		FADTrafficAgentView View;
		View.Actor = Actor;
		View.SpeedCMs = Controllable->TrafficGetForwardSpeedCMs();
		View.bStatic = Controllable->TrafficIsStaticObstacle() || Controllable->TrafficIsRecovering();
		AgentViews.Add(View);
	}

	// External perception entries (Step 9 generic extension): same view shape,
	// stale weaks pruned here so unregister-on-destroy is not mandatory.
	for (int32 Index = ExternalAgents.Num() - 1; Index >= 0; --Index)
	{
		AActor* Actor = ExternalAgents[Index].Get();
		IADTrafficControllable* Controllable = Cast<IADTrafficControllable>(Actor);
		if (!Actor || !Controllable)
		{
			ExternalAgents.RemoveAtSwap(Index);
			continue;
		}

		FADTrafficAgentView View;
		View.Actor = Actor;
		View.SpeedCMs = Controllable->TrafficGetForwardSpeedCMs();
		View.bStatic = Controllable->TrafficIsStaticObstacle() || Controllable->TrafficIsRecovering();
		AgentViews.Add(View);
	}

	// The player vehicle joins perception through the same Core interface:
	// traffic has no player-only code path (Step 6 §20).
	if (UWorld* World = GetWorld())
	{
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			APlayerController* PC = It->Get();
			APawn* Pawn = PC ? PC->GetPawn() : nullptr;
			if (IADTrafficControllable* PlayerVehicle = Cast<IADTrafficControllable>(Pawn))
			{
				FADTrafficAgentView View;
				View.Actor = Pawn;
				View.SpeedCMs = PlayerVehicle->TrafficGetForwardSpeedCMs();
				View.bStatic = PlayerVehicle->TrafficIsStaticObstacle();
				AgentViews.Add(View);
			}
		}
	}
}

void AADTrafficManager::CollectSpawnCandidates(TArray<TTuple<AADRoadSegment*, bool, int32, float>>& OutCandidates) const
{
	OutCandidates.Reset();

	AADRoadGraph* Graph = AADRoadGraph::Get(GetWorld());
	if (!Graph)
	{
		static bool bWarnedNoGraph = false;
		if (!bWarnedNoGraph)
		{
			bWarnedNoGraph = true;
			UE_LOG(LogADTraffic, Warning, TEXT("Traffic manager: no AADRoadGraph in the level; spawning disabled."));
		}
		return;
	}

	FVector PlayerLocation = FVector::ZeroVector;
	const bool bHasPlayer = GetPlayerLocation(PlayerLocation);

	for (AADRoadSegment* Segment : Graph->GetSegments())
	{
		if (!Segment)
		{
			continue;
		}
		const float Length = Segment->GetSplineLengthCM();
		if (Length < 1000.0f)
		{
			continue;
		}

		for (int32 DirectionIndex = 0; DirectionIndex < 2; ++DirectionIndex)
		{
			const bool bAlong = (DirectionIndex == 0);
			const int32 LaneCount = Segment->GetLaneCount(bAlong);
			for (int32 LaneIndex = 0; LaneIndex < LaneCount; ++LaneIndex)
			{
				FADLane Lane;
				if (Segment->GetLane(bAlong, LaneIndex, Lane) == false)
				{
					continue;
				}

				// Sample a few points along the lane as spawn positions.
				for (int32 Sample = 0; Sample <= 3; ++Sample)
				{
					const float S = Length * (0.2f + 0.2f * Sample);
					const FVector Point = Segment->GetLanePosition(Lane, S);

					if (bHasPlayer)
					{
						const float PlayerDistance = FVector::Dist2D(Point, PlayerLocation);
						if (PlayerDistance > TrafficConfig->SpawnDistanceAheadCM + TrafficConfig->SpawnDistanceBehindCM ||
							PlayerDistance < TrafficConfig->MinSpawnDistanceFromPlayerCM)
						{
							continue;
						}
					}

					OutCandidates.Add(MakeTuple(Segment, bAlong, LaneIndex, S));
				}
			}
		}
	}
}

bool AADTrafficManager::IsLanePointClear(const AADRoadSegment& Segment, const FADLane& Lane, float S) const
{
	const FVector Point = Segment.GetLanePosition(Lane, S);

	for (const FADTrafficAgentView& Agent : AgentViews)
	{
		const AActor* Actor = Agent.Actor.Get();
		if (!Actor)
		{
			continue;
		}
		float Radius = SPAWN_AGENT_CLEARANCE_CM;
		if (const IADTrafficControllable* Controllable = Cast<IADTrafficControllable>(Actor))
		{
			Radius = Controllable->TrafficGetBoundingRadiusCM();
		}
		if (FVector::Dist2D(Point, Actor->GetActorLocation()) < Radius + TrafficConfig->SpawnClearanceRadiusCM)
		{
			return false;
		}
	}
	return true;
}

TSubclassOf<AActor> AADTrafficManager::PickVehicleClass()
{
	if (!TrafficConfig || TrafficConfig->VehicleSet.Num() == 0)
	{
		static bool bWarnedEmptySet = false;
		if (!bWarnedEmptySet)
		{
			bWarnedEmptySet = true;
			UE_LOG(LogADTraffic, Warning, TEXT("Traffic config has an empty VehicleSet; spawning disabled."));
		}
		return nullptr;
	}

	float TotalWeight = 0.0f;
	for (const FADTrafficVehicleTypeEntry& Entry : TrafficConfig->VehicleSet)
	{
		if (Entry.PawnClass)
		{
			TotalWeight += FMath::Max(Entry.RelativeWeight, 0.0f);
		}
	}
	if (TotalWeight <= 0.0f)
	{
		return nullptr;
	}

	// Deterministic given the seeded stream: weighted rollout over the
	// config order (no sorting needed - the asset order is designer-owned).
	float Roll = SpawnRng.FRandRange(0.0f, TotalWeight);
	for (const FADTrafficVehicleTypeEntry& Entry : TrafficConfig->VehicleSet)
	{
		if (!Entry.PawnClass)
		{
			continue;
		}
		Roll -= FMath::Max(Entry.RelativeWeight, 0.0f);
		if (Roll <= 0.0f)
		{
			return Entry.PawnClass;
		}
	}
	return nullptr;
}

UADTrafficControllerComponent* AADTrafficManager::SpawnVehicleOnLane(AADRoadSegment* Segment, bool bAlong, int32 LaneIndex, float S)
{
	FADLane Lane;
	if (!Segment || Segment->GetLane(bAlong, LaneIndex, Lane) == false)
	{
		return nullptr;
	}
	if (IsLanePointClear(*Segment, Lane, S) == false)
	{
		return nullptr;
	}

	TSubclassOf<AActor> Class = PickVehicleClass();
	if (!Class)
	{
		return nullptr;
	}

	const FTransform SpawnTransform = Segment->GetLaneTransform(Lane, S);

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::DontSpawnIfColliding;
	Params.ObjectFlags |= RF_Transient; // traffic lifecycle is manager-owned

	AActor* Vehicle = GetWorld()->SpawnActor<AActor>(Class, SpawnTransform, Params);
	if (!Vehicle)
	{
		UE_LOG(LogADTraffic, Verbose, TEXT("Traffic spawn blocked (collision) on seg %d."), Segment->SegmentId.Id);
		return nullptr;
	}

	IADTrafficControllable* Controllable = Cast<IADTrafficControllable>(Vehicle);
	if (!Controllable)
	{
		UE_LOG(LogADTraffic, Warning, TEXT("Traffic class %s does not implement IADTrafficControllable; skipped."), *Class->GetName());
		Vehicle->Destroy();
		return nullptr;
	}
	Controllable->TrafficOnSpawnedAsTraffic();

	// The driving brain is a runtime component (traffic pawns stay plain
	// vehicle Blueprints; no traffic logic leaks into the pawn class).
	UADTrafficControllerComponent* Controller = NewObject<UADTrafficControllerComponent>(Vehicle);
	Controller->RegisterComponent();
	Controller->Configure(this, TrafficConfig);
	Controller->AssignLane(Segment, bAlong, LaneIndex, TrafficConfig->LaneOffsetJitterMaxCM,
		SpawnRng.RandRange(1, MAX_int32 - 1));

	FADTrafficEntry Entry;
	Entry.Actor = Vehicle;
	Entry.Controller = Controller;
	ActiveTraffic.Add(Entry);
	++Stats.SpawnedTotal;

	UE_LOG(LogADTraffic, Log, TEXT("Traffic spawned: %s on seg %d lane %d (active %d)."),
		*Vehicle->GetName(), Segment->SegmentId.Id, LaneIndex, ActiveTraffic.Num());
	return Controller;
}

void AADTrafficManager::UpdateSpawning()
{
	if (!bTrafficEnabled)
	{
		return;
	}

	const int32 Target = GetTargetVehicleCount();
	if (ActiveTraffic.Num() >= Target)
	{
		return;
	}

	int32 SpawnBudget = FMath::Min(TrafficConfig->MaxSpawnsPerUpdate, Target - ActiveTraffic.Num());
	if (SpawnBudget <= 0)
	{
		return;
	}

	TArray<TTuple<AADRoadSegment*, bool, int32, float>> Candidates;
	CollectSpawnCandidates(Candidates);

	while (SpawnBudget > 0 && Candidates.Num() > 0)
	{
		const int32 PickIndex = SpawnRng.RandRange(0, Candidates.Num() - 1);
		const TTuple<AADRoadSegment*, bool, int32, float> Candidate = Candidates[PickIndex];
		Candidates.RemoveAtSwap(PickIndex);

		if (SpawnVehicleOnLane(Candidate.Get<0>(), Candidate.Get<1>(), Candidate.Get<2>(), Candidate.Get<3>()))
		{
			--SpawnBudget;
		}
	}
}

void AADTrafficManager::UpdateDespawning()
{
	FVector PlayerLocation = FVector::ZeroVector;
	const bool bHasPlayer = GetPlayerLocation(PlayerLocation);

	for (int32 Index = ActiveTraffic.Num() - 1; Index >= 0; --Index)
	{
		const FADTrafficEntry& Entry = ActiveTraffic[Index];
		AActor* Actor = Entry.Actor.Get();

		if (!Actor)
		{
			// Stale entry: the pawn was destroyed elsewhere (level teardown).
			ActiveTraffic.RemoveAtSwap(Index);
			++Stats.DespawnedTotal;
			continue;
		}

		if (bHasPlayer &&
			FVector::Dist2D(Actor->GetActorLocation(), PlayerLocation) > TrafficConfig->DespawnDistanceCM)
		{
			// Far beyond the active band and off-screen by construction; pooling
			// can replace Destroy later without touching call sites.
			if (Entry.Controller.IsValid())
			{
				Entry.Controller->ClearAssignment();
			}
			Actor->Destroy();
			ActiveTraffic.RemoveAtSwap(Index);
			++Stats.DespawnedTotal;
			UE_LOG(LogADTraffic, Verbose, TEXT("Traffic despawned (far from player); active %d."), ActiveTraffic.Num());
		}
	}
}

void AADTrafficManager::UpdateVehicleScheduling()
{
	FVector PlayerLocation = FVector::ZeroVector;
	const bool bHasPlayer = GetPlayerLocation(PlayerLocation);

	for (const FADTrafficEntry& Entry : ActiveTraffic)
	{
		UADTrafficControllerComponent* Controller = Entry.Controller.Get();
		if (!Controller)
		{
			continue;
		}

		int32 Divisor = 1;
		if (bHasPlayer)
		{
			const AActor* Actor = Entry.Actor.Get();
			const float Distance = Actor ? FVector::Dist2D(Actor->GetActorLocation(), PlayerLocation) : 0.0f;
			if (Distance > TrafficConfig->DistantUpdateDistanceCM)
			{
				Divisor = FMath::Max(TrafficConfig->DistantUpdateDivisor, 1);
			}
		}
		Controller->SetUpdateThinning(Divisor);
	}
}

void AADTrafficManager::DrawDebugViews()
{
#if !UE_BUILD_SHIPPING
	const UADDeveloperSettings* Settings = GetDefault<UADDeveloperSettings>();
	if (!Settings || !Settings->bShowDebugOverlays)
	{
		AADTrafficIntersection::SetDebugDrawEnabled(false);
		return;
	}

	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	AADRoadGraph* Graph = AADRoadGraph::Get(World);

	// --- Road graph: nodes (white) + segment centerlines (silver) ------------
	if (bDrawRoadGraph && Graph)
	{
		for (const TObjectPtr<AADRoadSegment>& Segment : Graph->GetSegments())
		{
			if (!Segment || !Segment->GetSpline())
			{
				continue;
			}
			const USplineComponent* Spline = Segment->GetSpline();
			const int32 PointCount = Spline->GetNumberOfSplinePoints();
			for (int32 PointIndex = 0; PointIndex < PointCount - 1; ++PointIndex)
			{
				DrawDebugLine(World,
					Spline->GetLocationAtSplinePoint(PointIndex, ESplineCoordinateSpace::World),
					Spline->GetLocationAtSplinePoint(PointIndex + 1, ESplineCoordinateSpace::World),
					FColor::Silver, false, -1.0f, SDPG_World, 4.0f);
			}
			if (Segment->StartNode)
			{
				DrawDebugSphere(World, Segment->StartNode->GetNodePosition() + FVector(0, 0, 100.0f), 50.0f, 10, FColor::White, false, -1.0f, SDPG_World);
			}
			if (Segment->EndNode)
			{
				DrawDebugSphere(World, Segment->EndNode->GetNodePosition() + FVector(0, 0, 100.0f), 50.0f, 10, FColor::White, false, -1.0f, SDPG_World);
			}
		}
	}

	// --- Lanes: direction arrows + ids (green = with spline, orange = against) --
	if (bDrawLanes && Graph)
	{
		for (const TObjectPtr<AADRoadSegment>& Segment : Graph->GetSegments())
		{
			if (!Segment)
			{
				continue;
			}
			const float Length = Segment->GetSplineLengthCM();
			for (int32 DirectionIndex = 0; DirectionIndex < 2; ++DirectionIndex)
			{
				const bool bAlong = (DirectionIndex == 0);
				const int32 LaneCount = Segment->GetLaneCount(bAlong);
				const FColor LaneColor = bAlong ? FColor::Green : FColor::Orange;
				for (int32 LaneIndex = 0; LaneIndex < LaneCount; ++LaneIndex)
				{
					FADLane Lane;
					if (Segment->GetLane(bAlong, LaneIndex, Lane) == false)
					{
						continue;
					}
					for (float S = 0.0f; S < Length; S += 250.0f)
					{
						const FVector Position = Segment->GetLanePosition(Lane, S);
						const FVector Direction = Segment->GetLaneDirection(Lane, S);
						DrawDebugDirectionalArrow(World, Position, Position + Direction * 120.0f,
							50.0f, LaneColor, false, -1.0f, SDPG_World, 1.0f);
					}
					DrawDebugString(World, Segment->GetLanePosition(Lane, Length * 0.5f) + FVector(0, 0, 80.0f),
						FString::Printf(TEXT("seg %d %s lane %d"), Segment->SegmentId.Id,
							bAlong ? TEXT("fwd") : TEXT("rev"), LaneIndex),
						nullptr, LaneColor, 0.0f, true);
				}
			}
		}
	}

	// --- Vehicles: state pylon + telemetry text --------------------------------
	if (bDrawVehicles)
	{
		for (const FADTrafficEntry& Entry : ActiveTraffic)
		{
			AActor* Actor = Entry.Actor.Get();
			const UADTrafficControllerComponent* Controller = Entry.Controller.Get();
			if (!Actor || !Controller)
			{
				continue;
			}

			const FADTrafficVehicleTelemetry T = Controller->GetTelemetry();
			const UEnum* StateEnum = StaticEnum<EADTrafficVehicleState>();
			const FString StateName = StateEnum
				? StateEnum->GetNameStringByValue(static_cast<int64>(T.State))
				: TEXT("?");

			const FVector Position = Actor->GetActorLocation();
			DrawDebugLine(World, Position, Position + FVector(0, 0, 180.0f),
				T.bStopped ? FColor::Red : FColor::Yellow, false, -1.0f, SDPG_World, 2.0f);
			DrawDebugString(World, Position + FVector(0, 0, 220.0f),
				FString::Printf(TEXT("[%s] seg %d lane %d\n%.0f -> %.0f km/h\ngap %s\nroute +%d"),
					*StateName,
					T.CurrentSegment ? T.CurrentSegment->SegmentId.Id : 0,
					T.CurrentLaneIndex, T.CurrentSpeedKMH, T.TargetSpeedKMH,
					T.DistanceToVehicleAheadCM >= 0.0f ? *FString::Printf(TEXT("%.0f cm"), T.DistanceToVehicleAheadCM) : TEXT("-"),
					T.RouteSegmentsRemaining),
				nullptr, T.bStopped ? FColor::Red : FColor::Yellow, 0.0f, true);
		}
	}

	// --- Intersections: the group actor draws its own phase spheres ------------
	AADTrafficIntersection::SetDebugDrawEnabled(bDrawIntersections);

	// --- Spawn zones: candidate points (green) + despawn boundary (blue) -------
	if (bDrawSpawnZones && TrafficConfig)
	{
		TArray<TTuple<AADRoadSegment*, bool, int32, float>> Candidates;
		CollectSpawnCandidates(Candidates);
		for (const TTuple<AADRoadSegment*, bool, int32, float>& Candidate : Candidates)
		{
			FADLane Lane;
			if (Candidate.Get<0>()->GetLane(Candidate.Get<1>(), Candidate.Get<2>(), Lane))
			{
				DrawDebugSphere(World, Candidate.Get<0>()->GetLanePosition(Lane, Candidate.Get<3>()),
					40.0f, 8, FColor::Green, false, -1.0f, SDPG_World);
			}
		}

		FVector PlayerLocation;
		if (GetPlayerLocation(PlayerLocation))
		{
			DrawDebugCircle(World, PlayerLocation, TrafficConfig->DespawnDistanceCM, 64,
				FColor::Blue, false, -1.0f, 0, 4.0f, FVector(1, 0, 0), FVector(0, 1, 0), false);
		}
	}

	// --- Stats line --------------------------------------------------------------
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(918273, -1.0f, FColor::Cyan,
			FString::Printf(TEXT("[ApexTraffic] active %d / target %d | spawned %d despawned %d recovered %d"),
				Stats.ActiveVehicles, Stats.MaxVehicles, Stats.SpawnedTotal, Stats.DespawnedTotal, Stats.RecoveriesTotal));
	}
#endif
}
