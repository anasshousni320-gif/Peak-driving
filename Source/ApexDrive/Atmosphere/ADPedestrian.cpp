// ADPedestrian.cpp - Implementation of AADPedestrian.
// Location: Source/ApexDrive/Atmosphere/ADPedestrian.cpp
#include "Atmosphere/ADPedestrian.h"

#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

namespace
{
	/** Arrival radius per leg (cm). */
	constexpr float ADPedArriveCM = 120.0f;
	/** Idle pause after finishing a route (seconds, randomized). */
	constexpr float ADPedIdleMin = 2.0f;
	constexpr float ADPedIdleMax = 8.0f;
}

AADPedestrian::AADPedestrian()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.2f;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("PedRoot"));
}

void AADPedestrian::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (PedState == EADPedestrianState::Idle)
	{
		IdleTimeLeft -= DeltaSeconds;
		return;
	}
	if (AdvanceRoute(DeltaSeconds))
	{
		PedState = EADPedestrianState::Idle;
		IdleTimeLeft = FMath::RandRange(ADPedIdleMin, ADPedIdleMax);
	}
	else if (bCrossFirstLeg && CurrentLeg == 0)
	{
		PedState = EADPedestrianState::Crossing;
	}
	else
	{
		PedState = EADPedestrianState::Walking;
	}
}

void AADPedestrian::WalkRoute(const TArray<FVector>& Legs, bool bCrossFirst)
{
	RouteLegs.Reset();
	for (const FVector& Leg : Legs)
	{
		FVector Pinned = Leg;
		Pinned.Z = GetActorLocation().Z; // Street level: no climbing.
		RouteLegs.Add(Pinned);
	}
	CurrentLeg = 0;
	bCrossFirstLeg = bCrossFirst && RouteLegs.Num() > 1;
	PedState = RouteLegs.Num() > 0
		? (bCrossFirstLeg ? EADPedestrianState::Crossing : EADPedestrianState::Walking)
		: EADPedestrianState::Idle;
}

void AADPedestrian::BeginPlay()
{
	Super::BeginPlay();
	IdleTimeLeft = FMath::RandRange(0.0f, ADPedIdleMax);
}

bool AADPedestrian::AdvanceRoute(float DeltaSeconds)
{
	if (!RouteLegs.IsValidIndex(CurrentLeg))
	{
		return true;
	}
	const FVector Location = GetActorLocation();
	const FVector Target = RouteLegs[CurrentLeg];
	const FVector Delta = Target - Location;
	const float Distance = Delta.Size2D();
	if (Distance <= ADPedArriveCM)
	{
		++CurrentLeg;
		return !RouteLegs.IsValidIndex(CurrentLeg);
	}
	const FVector Step = Delta.GetSafeNormal2D() * FMath::Min(WalkSpeedCMs * DeltaSeconds, Distance);
	FHitResult Hit;
	SetActorLocation(Location + Step, true, &Hit);
	if (!Hit.bBlockingHit)
	{
		SetActorRotation(Step.Rotation());
	}
	return false;
}
