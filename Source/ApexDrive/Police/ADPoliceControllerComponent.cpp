// ADPoliceControllerComponent.cpp - Implementation of UADPoliceControllerComponent.
// Location: Source/ApexDrive/Police/ADPoliceControllerComponent.cpp
#include "Police/ADPoliceControllerComponent.h"

#include "ApexDrive.h" // LogApexDrive
#include "Core/ADTrafficControllable.h"
#include "Core/ADPoliceRouteProvider.h"
#include "Police/ADPoliceConfigDataAsset.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Actor.h"
#include "Engine/World.h"

namespace
{
	/** cm/s per km/h. */
	constexpr float KMH_TO_CMS = 100000.0f / 3600.0f;
	/** Steering saturates at this heading error (radians). */
	constexpr float ADSteerSaturationRadians = 0.6f;
}

UADPoliceControllerComponent::UADPoliceControllerComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.15f;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UADPoliceControllerComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (PoliceState == EADPoliceState::Inactive)
	{
		return;
	}
	UpdateMovement(DeltaTime);
}

void UADPoliceControllerComponent::Configure(const UADPoliceConfigDataAsset* InConfig, IADPoliceRouteProvider* InProvider)
{
	Config = InConfig;
	RouteProvider = InProvider;
}

void UADPoliceControllerComponent::AssignPatrol()
{
	TargetPawn = nullptr;
	bSpottedLatch = false;
	if (SetState(EADPoliceState::Patrol))
	{
		PickPatrolPoint();
	}
}

void UADPoliceControllerComponent::InvestigateAt(const FVector& Location)
{
	FocusPoint = Location;
	bHasFocusPoint = true;
	SetState(EADPoliceState::Investigate);
}

void UADPoliceControllerComponent::Pursue(APawn* Target)
{
	TargetPawn = Target;
	bSpottedLatch = true;
	SetState(EADPoliceState::Pursuit);
}

void UADPoliceControllerComponent::SearchAt(const FVector& Location)
{
	TargetPawn = nullptr;
	FocusPoint = Location;
	bHasFocusPoint = true;
	SearchElapsedSeconds = 0.0f;
	SearchAngleRadians = 0.0f;
	SetState(EADPoliceState::Search);
}

void UADPoliceControllerComponent::ReturnToPatrol()
{
	TargetPawn = nullptr;
	SetState(EADPoliceState::Returning);
	PickPatrolPoint();
}

void UADPoliceControllerComponent::Deactivate()
{
	IssueStop();
	TargetPawn = nullptr;
	bHasFocusPoint = false;
	SetState(EADPoliceState::Inactive);
	SetComponentTickEnabled(false);
}

bool UADPoliceControllerComponent::SensePlayer(APawn* PlayerPawn) const
{
	if (!IsValid(PlayerPawn) || !Config)
	{
		return false;
	}
	const AActor* Owner = GetOwner();
	if (!IsValid(Owner))
	{
		return false;
	}
	return FVector::Dist(Owner->GetActorLocation(), PlayerPawn->GetActorLocation()) <= Config->SightRadiusCM;
}

void UADPoliceControllerComponent::BeginPlay()
{
	Super::BeginPlay();
}

void UADPoliceControllerComponent::EndPlay(EEndPlayReason::Type EndPlayReason)
{
	IssueStop();
	Super::EndPlay(EndPlayReason);
}

void UADPoliceControllerComponent::UpdateMovement(float DeltaSeconds)
{
	if (!Config)
	{
		return;
	}
	AActor* Owner = GetOwner();
	APawn* Target = TargetPawn.Get();
	if (!IsValid(Owner))
	{
		return;
	}
	const FVector OwnerLocation = Owner->GetActorLocation();

	switch (PoliceState)
	{
	case EADPoliceState::Patrol:
	case EADPoliceState::Returning:
		if (!bHasFocusPoint)
		{
			PickPatrolPoint();
		}
		if (bHasFocusPoint)
		{
			if (FVector::Dist(OwnerLocation, FocusPoint) <= Config->ArriveRadiusCM)
			{
				if (PoliceState == EADPoliceState::Returning)
				{
					AssignPatrol();
				}
				else
				{
					PickPatrolPoint();
				}
			}
			else
			{
				DriveToward(FocusPoint, Config->PatrolMaxKMH, Config->ArriveRadiusCM);
			}
		}
		break;

	case EADPoliceState::Investigate:
		if (bHasFocusPoint)
		{
			if (FVector::Dist(OwnerLocation, FocusPoint) <= Config->ArriveRadiusCM)
			{
				SearchAt(FocusPoint); // Look around, then drift back to patrol.
			}
			else
			{
				DriveToward(FocusPoint, Config->PatrolMaxKMH, Config->ArriveRadiusCM);
			}
		}
		break;

	case EADPoliceState::Pursuit:
	{
		if (!IsValid(Target))
		{
			SearchAt(OwnerLocation);
			break;
		}
		const float DistanceCM = FVector::Dist(OwnerLocation, Target->GetActorLocation());
		if (DistanceCM > Config->LoseSightRadiusCM)
		{
			const FVector LastKnown = Target->GetActorLocation();
			SearchAt(LastKnown);
			OnTargetLost.Broadcast(this);
			break;
		}
		// Intercept lead: aim ahead of the target by its velocity.
		FVector AimPoint = Target->GetActorLocation();
		if (const APawn* TargetPawnPtr = Target)
		{
			AimPoint += TargetPawnPtr->GetVelocity() * 0.5f;
			AimPoint.Z = OwnerLocation.Z;
		}
		if (DistanceCM <= Config->FollowDistanceCM)
		{
			// Maintain distance: hold position instead of ramming.
			IssueStop();
		}
		else
		{
			DriveToward(AimPoint, Config->PursuitMaxKMH, Config->FollowDistanceCM * 0.5f);
		}
		break;
	}

	case EADPoliceState::Search:
		SearchElapsedSeconds += DeltaSeconds;
		SearchAngleRadians += DeltaSeconds * 0.5f;
		if (bHasFocusPoint)
		{
			const FVector OrbitPoint = FocusPoint + FVector(
				FMath::Cos(SearchAngleRadians) * Config->SearchOrbitRadiusCM,
				FMath::Sin(SearchAngleRadians) * Config->SearchOrbitRadiusCM, 0.0f);
			DriveToward(OrbitPoint, Config->PatrolMaxKMH, Config->ArriveRadiusCM);
		}
		break;

	case EADPoliceState::Inactive:
	default:
		break;
	}
}

void UADPoliceControllerComponent::DriveToward(const FVector& Point, float MaxKMH, float ArriveRadiusCM)
{
	IADTrafficControllable* Controllable = GetControllable();
	if (!Controllable)
	{
		return;
	}
	AActor* Owner = GetOwner();
	const float DistanceCM = FVector::Dist(Owner->GetActorLocation(), Point);
	const float SpeedCMs = Controllable->TrafficGetSpeedCMs();

	FADTrafficCommand Command;
	Command.Steering = ComputeSteering(Point);

	const float MaxCMs = MaxKMH > 0.0f ? MaxKMH * KMH_TO_CMS : 1e9f;
	if (DistanceCM <= ArriveRadiusCM || SpeedCMs > MaxCMs)
	{
		// Mirror traffic standstill handling: handbrake at hold, brake on approach.
		if (DistanceCM <= ArriveRadiusCM && SpeedCMs < 50.0f)
		{
			Command.bHandbrake = true;
		}
		else
		{
			Command.Brake = 0.7f;
		}
	}
	else
	{
		Command.Throttle = DistanceCM > ArriveRadiusCM * 3.0f ? 1.0f : 0.5f;
	}
	Command.ClampToValidRange();
	Controllable->TrafficApplyCommand(Command);
}

void UADPoliceControllerComponent::IssueStop()
{
	if (IADTrafficControllable* Controllable = GetControllable())
	{
		FADTrafficCommand Command;
		if (Controllable->TrafficGetSpeedCMs() < 50.0f)
		{
			Command.bHandbrake = true;
		}
		else
		{
			Command.Brake = 0.8f;
		}
		Command.ClampToValidRange();
		Controllable->TrafficApplyCommand(Command);
	}
}

float UADPoliceControllerComponent::ComputeSteering(const FVector& Point) const
{
	const AActor* Owner = GetOwner();
	if (!IsValid(Owner))
	{
		return 0.0f;
	}
	const FVector ToTarget = (Point - Owner->GetActorLocation()).GetSafeNormal2D();
	const FVector Forward = Owner->GetActorForwardVector().GetSafeNormal2D();
	const float Dot = FMath::Clamp(FVector::DotProduct(Forward, ToTarget), -1.0f, 1.0f);
	const float Angle = FMath::Acos(Dot);
	const float Sign = FVector::CrossProduct(Forward, ToTarget).Z >= 0.0f ? 1.0f : -1.0f;
	return FMath::Clamp(Sign * Angle / ADSteerSaturationRadians, -1.0f, 1.0f);
}

IADTrafficControllable* UADPoliceControllerComponent::GetControllable() const
{
	return Cast<IADTrafficControllable>(GetOwner());
}

bool UADPoliceControllerComponent::SetState(EADPoliceState NewState)
{
	if (PoliceState == NewState)
	{
		return true;
	}
	if (!ADPoliceCanTransition(PoliceState, NewState))
	{
		UE_LOG(LogApexDrive, Warning, TEXT("Police unit %s: illegal transition %d -> %d."),
			GetOwner() ? *GetOwner()->GetName() : TEXT("?"),
			static_cast<int32>(PoliceState), static_cast<int32>(NewState));
		return false;
	}
	PoliceState = NewState;
	SetComponentTickEnabled(NewState != EADPoliceState::Inactive);
	SearchElapsedSeconds = 0.0f;
	return true;
}

void UADPoliceControllerComponent::PickPatrolPoint()
{
	AActor* Owner = GetOwner();
	if (!IsValid(Owner))
	{
		return;
	}
	const FVector OwnerLocation = Owner->GetActorLocation();
	FVector Point = FVector::ZeroVector;
	if (RouteProvider && RouteProvider->GetPatrolPoint(OwnerLocation, 15000.0f, Point))
	{
		FocusPoint = Point;
		bHasFocusPoint = true;
		return;
	}
	// Free-space fallback (no provider in level): ring offset, same heading.
	const float Angle = FMath::RandRange(0.0f, 2.0f * PI);
	FocusPoint = OwnerLocation + FVector(FMath::Cos(Angle) * 8000.0f, FMath::Sin(Angle) * 8000.0f, 0.0f);
	bHasFocusPoint = true;
}
