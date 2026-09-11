// ADMissionObjective.cpp - Objective framework + concrete objective logic.
// Location: Source/ApexDrive/Missions/ADMissionObjective.cpp
#include "Missions/ADMissionObjective.h"

#include "ApexDrive.h" // LogApexDrive
#include "Core/ADTrafficControllable.h"
#include "Missions/ADMissionLocationMarker.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Actor.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

//~ Base ----------------------------------------------------------------------

void UADMissionObjective::Initialize(const FADMissionObjectiveDef& InDef)
{
	ObjectiveDef = InDef;
	ObjectiveState = EADMissionObjectiveState::Inactive;
	Progress01 = 0.0f;
	StatusText.Reset();
	CachedTargetActor = nullptr;
	bHasCachedLocation = false;
}

void UADMissionObjective::Activate(UWorld* /*World*/)
{
	if (ObjectiveState == EADMissionObjectiveState::Active)
	{
		return;
	}
	ObjectiveState = EADMissionObjectiveState::Active;
}

void UADMissionObjective::UpdateObjective(float /*DeltaSeconds*/, APawn* /*PlayerPawn*/)
{
	// Base does nothing; concrete classes implement their own checks.
}

void UADMissionObjective::Deactivate()
{
	if (ObjectiveState == EADMissionObjectiveState::Active)
	{
		ObjectiveState = EADMissionObjectiveState::Inactive;
	}
}

void UADMissionObjective::ResetObjective()
{
	ObjectiveState = EADMissionObjectiveState::Inactive;
	Progress01 = 0.0f;
	StatusText.Reset();
	CachedTargetActor = nullptr;
	bHasCachedLocation = false;
}

void UADMissionObjective::CompleteObjective()
{
	if (ObjectiveState != EADMissionObjectiveState::Active)
	{
		return;
	}
	ObjectiveState = EADMissionObjectiveState::Completed;
	Progress01 = 1.0f;
}

void UADMissionObjective::FailObjective(const FString& Reason)
{
	if (ObjectiveState != EADMissionObjectiveState::Active)
	{
		return;
	}
	ObjectiveState = EADMissionObjectiveState::Failed;
	StatusText = Reason;
	UE_LOG(LogApexDrive, Log, TEXT("Mission objective %s failed: %s"),
		*ObjectiveDef.ObjectiveID.ToString(), *Reason);
}

bool UADMissionObjective::ResolveTargetLocation(UWorld* World, FVector& OutLocation) const
{
	if (!ObjectiveDef.TargetActorTag.IsNone() && World)
	{
		if (AActor* Found = FindActorWithTag(World, ObjectiveDef.TargetActorTag))
		{
			OutLocation = Found->GetActorLocation();
			return true;
		}
	}
	OutLocation = ObjectiveDef.TargetLocation;
	return true;
}

AActor* UADMissionObjective::FindActorWithTag(UWorld* World, FName Tag)
{
	if (!World || Tag.IsNone())
	{
		return nullptr;
	}

	// Markers first: the stable data-driven reference for mission locations.
	TArray<AActor*> Markers;
	UGameplayStatics::GetAllActorsOfClass(World, AADMissionLocationMarker::StaticClass(), Markers);
	for (AActor* Marker : Markers)
	{
		if (IsValid(Marker))
		{
			if (const AADMissionLocationMarker* LocationMarker = Cast<AADMissionLocationMarker>(Marker))
			{
				if (LocationMarker->GetLocationTag() == Tag)
				{
					return Marker;
				}
			}
			if (Marker->ActorHasTag(Tag))
			{
				return Marker;
			}
		}
	}

	TArray<AActor*> Tagged;
	UGameplayStatics::GetAllActorsWithTag(World, Tag, Tagged);
	return Tagged.Num() > 0 ? Tagged[0] : nullptr;
}

float UADMissionObjective::GetPawnSpeedKMH(APawn* Pawn)
{
	if (!IsValid(Pawn))
	{
		return 0.0f;
	}
	if (IADTrafficControllable* Controllable = Cast<IADTrafficControllable>(Pawn))
	{
		return Controllable->TrafficGetSpeedCMs() * 3600.0f / 100000.0f;
	}
	return Pawn->GetVelocity().Size() * 3600.0f / 100000.0f;
}

UADMissionObjective* UADMissionObjective::CreateObjectiveForDef(const FADMissionObjectiveDef& Def, UObject* Outer)
{
	UClass* ObjectiveClass = UADDriveToObjective::StaticClass();
	switch (Def.ObjectiveType)
	{
	case EADMissionObjectiveType::DriveToLocation:
		ObjectiveClass = UADDriveToObjective::StaticClass();
		break;
	case EADMissionObjectiveType::ReachSpeed:
		ObjectiveClass = UADReachSpeedObjective::StaticClass();
		break;
	case EADMissionObjectiveType::FollowVehicle:
		ObjectiveClass = UADFollowVehicleObjective::StaticClass();
		break;
	case EADMissionObjectiveType::AvoidDamage:
		ObjectiveClass = UADAvoidDamageObjective::StaticClass();
		break;
	case EADMissionObjectiveType::DeliverVehicle:
		ObjectiveClass = UADDeliverVehicleObjective::StaticClass();
		break;
	case EADMissionObjectiveType::StayInsideArea:
		ObjectiveClass = UADStayInsideAreaObjective::StaticClass();
		break;
	case EADMissionObjectiveType::WaitForTime:
		ObjectiveClass = UADWaitForTimeObjective::StaticClass();
		break;
	case EADMissionObjectiveType::CollectVehicle:
		ObjectiveClass = UADCollectVehicleObjective::StaticClass();
		break;
	default:
		UE_LOG(LogApexDrive, Warning, TEXT("Unknown objective type for %s; falling back to DriveToLocation."),
			*Def.ObjectiveID.ToString());
		break;
	}

	UADMissionObjective* Objective = NewObject<UADMissionObjective>(Outer, ObjectiveClass);
	if (Objective)
	{
		Objective->Initialize(Def);
	}
	return Objective;
}

//~ DriveTo -------------------------------------------------------------------

void UADDriveToObjective::Activate(UWorld* World)
{
	Super::Activate(World);
	StartDistanceCM = -1.0f;
	if (World)
	{
		FVector Resolved = ObjectiveDef.TargetLocation;
		ResolveTargetLocation(World, Resolved);
		CachedLocation = Resolved;
		bHasCachedLocation = true;
	}
	else
	{
		CachedLocation = ObjectiveDef.TargetLocation;
		bHasCachedLocation = true;
	}
	SetStatus(TEXT("Drive to the marked location."));
}

void UADDriveToObjective::UpdateObjective(float /*DeltaSeconds*/, APawn* PlayerPawn)
{
	if (ObjectiveState != EADMissionObjectiveState::Active || !IsValid(PlayerPawn))
	{
		return;
	}
	const float Radius = FMath::Max(ObjectiveDef.RadiusCM, 1.0f);
	const float DistanceCM = FVector::Dist(PlayerPawn->GetActorLocation(), CachedLocation);
	if (StartDistanceCM < 0.0f)
	{
		StartDistanceCM = FMath::Max(DistanceCM, Radius);
	}
	const float Denominator = FMath::Max(StartDistanceCM - Radius, 1.0f);
	SetProgress(1.0f - FMath::Clamp((DistanceCM - Radius) / Denominator, 0.0f, 1.0f));
	SetStatus(FString::Printf(TEXT("Drive to the location (%dm)."), FMath::Max(FMath::RoundToInt(DistanceCM / 100.0f), 0)));
	if (DistanceCM <= Radius)
	{
		CompleteObjective();
	}
}

//~ ReachSpeed ------------------------------------------------------------------

void UADReachSpeedObjective::UpdateObjective(float DeltaSeconds, APawn* PlayerPawn)
{
	if (ObjectiveState != EADMissionObjectiveState::Active || !IsValid(PlayerPawn))
	{
		return;
	}
	const float TargetKMH = FMath::Max(ObjectiveDef.TargetSpeedKMH, 0.0f);
	const float SpeedKMH = GetPawnSpeedKMH(PlayerPawn);
	SetProgress(TargetKMH > 0.0f ? FMath::Clamp(SpeedKMH / TargetKMH, 0.0f, 1.0f) : 1.0f);

	if (SpeedKMH >= TargetKMH)
	{
		if (ObjectiveDef.HoldTimeSeconds <= 0.0f)
		{
			CompleteObjective();
			return;
		}
		HoldElapsedSeconds += DeltaSeconds;
		SetStatus(FString::Printf(TEXT("Hold %.0f km/h (%.1fs)."), TargetKMH, HoldElapsedSeconds));
		if (HoldElapsedSeconds >= ObjectiveDef.HoldTimeSeconds)
		{
			CompleteObjective();
		}
	}
	else
	{
		HoldElapsedSeconds = 0.0f;
		SetStatus(FString::Printf(TEXT("Reach %.0f km/h (now %.0f)."), TargetKMH, SpeedKMH));
	}
}

void UADReachSpeedObjective::ResetObjective()
{
	Super::ResetObjective();
	HoldElapsedSeconds = 0.0f;
}

//~ FollowVehicle ---------------------------------------------------------------

void UADFollowVehicleObjective::Activate(UWorld* World)
{
	Super::Activate(World);
	CachedWorld = World;
	InsideElapsedSeconds = 0.0f;
	if (!CachedTargetActor.IsValid() && World && !ObjectiveDef.TargetActorTag.IsNone())
	{
		CachedTargetActor = FindActorWithTag(World, ObjectiveDef.TargetActorTag);
	}
	if (!CachedTargetActor.IsValid())
	{
		SetStatus(TEXT("Waiting for the target vehicle..."));
	}
}

void UADFollowVehicleObjective::UpdateObjective(float DeltaSeconds, APawn* PlayerPawn)
{
	if (ObjectiveState != EADMissionObjectiveState::Active)
	{
		return;
	}
	AActor* Target = CachedTargetActor.Get();
	if (!IsValid(Target) && CachedWorld && !ObjectiveDef.TargetActorTag.IsNone())
	{
		// Late resolve: traffic vehicles may spawn after mission start.
		Target = FindActorWithTag(CachedWorld, ObjectiveDef.TargetActorTag);
		CachedTargetActor = Target;
	}
	if (!IsValid(Target) || !IsValid(PlayerPawn))
	{
		return;
	}
	const float MaxDistanceCM = FMath::Max(ObjectiveDef.RadiusCM, 1.0f);
	const float RequiredSeconds = FMath::Max(ObjectiveDef.DurationSeconds, 0.0f);
	const float DistanceCM = FVector::Dist(PlayerPawn->GetActorLocation(), Target->GetActorLocation());

	if (DistanceCM <= MaxDistanceCM)
	{
		InsideElapsedSeconds += DeltaSeconds;
		SetProgress(RequiredSeconds > 0.0f ? FMath::Clamp(InsideElapsedSeconds / RequiredSeconds, 0.0f, 1.0f) : 1.0f);
		SetStatus(FString::Printf(TEXT("Follow the vehicle (%.1fs / %.0fs)."), InsideElapsedSeconds, RequiredSeconds));
		if (InsideElapsedSeconds >= RequiredSeconds)
		{
			CompleteObjective();
		}
	}
	else
	{
		InsideElapsedSeconds = 0.0f;
		SetProgress(0.0f);
		SetStatus(FString::Printf(TEXT("Catch up to the vehicle (%dm)."), FMath::Max(FMath::RoundToInt(DistanceCM / 100.0f), 0)));
	}
}

void UADFollowVehicleObjective::ResetObjective()
{
	Super::ResetObjective();
	InsideElapsedSeconds = 0.0f;
	CachedWorld = nullptr;
}

void UADFollowVehicleObjective::SetTargetActor(AActor* InActor)
{
	CachedTargetActor = InActor;
}

//~ AvoidDamage -----------------------------------------------------------------

void UADAvoidDamageObjective::Activate(UWorld* World)
{
	Super::Activate(World);
	SetStatus(TEXT("Avoid damage."));
}

void UADAvoidDamageObjective::ReportDamage(float DamageAmount)
{
	if (ObjectiveState != EADMissionObjectiveState::Active || DamageAmount <= 0.0f)
	{
		return;
	}
	AccumulatedDamage += DamageAmount;
	const float Budget = ObjectiveDef.MaxDamageAllowed;
	if (Budget <= 0.0f || AccumulatedDamage > Budget)
	{
		FailObjective(FString::Printf(TEXT("Vehicle damaged (%.1f / %.1f)."), AccumulatedDamage, FMath::Max(Budget, 0.0f)));
	}
	else
	{
		SetStatus(FString::Printf(TEXT("Avoid damage (%.1f / %.1f)."), AccumulatedDamage, Budget));
	}
}

void UADAvoidDamageObjective::ResetObjective()
{
	Super::ResetObjective();
	AccumulatedDamage = 0.0f;
}

//~ DeliverVehicle ---------------------------------------------------------------

void UADDeliverVehicleObjective::Activate(UWorld* World)
{
	Super::Activate(World);
	if (World)
	{
		FVector Resolved = ObjectiveDef.TargetLocation;
		ResolveTargetLocation(World, Resolved);
		CachedLocation = Resolved;
		bHasCachedLocation = true;
	}
	else
	{
		CachedLocation = ObjectiveDef.TargetLocation;
		bHasCachedLocation = true;
	}
	SetStatus(TEXT("Deliver the vehicle."));
}

void UADDeliverVehicleObjective::UpdateObjective(float /*DeltaSeconds*/, APawn* PlayerPawn)
{
	if (ObjectiveState != EADMissionObjectiveState::Active || !IsValid(PlayerPawn))
	{
		return;
	}
	if (!ObjectiveDef.RequiredVehicleTag.IsNone() && !PlayerPawn->ActorHasTag(ObjectiveDef.RequiredVehicleTag))
	{
		SetStatus(TEXT("Wrong vehicle for this delivery."));
		SetProgress(0.0f);
		return;
	}
	const float Radius = FMath::Max(ObjectiveDef.RadiusCM, 1.0f);
	const float DistanceCM = FVector::Dist(PlayerPawn->GetActorLocation(), CachedLocation);
	SetProgress(FMath::Clamp(1.0f - (DistanceCM - Radius) / FMath::Max(DistanceCM, 1.0f), 0.0f, 1.0f));
	SetStatus(FString::Printf(TEXT("Deliver the vehicle (%dm)."), FMath::Max(FMath::RoundToInt(DistanceCM / 100.0f), 0)));
	if (DistanceCM <= Radius)
	{
		CompleteObjective();
	}
}

//~ StayInsideArea ----------------------------------------------------------------

void UADStayInsideAreaObjective::Activate(UWorld* World)
{
	Super::Activate(World);
	if (World)
	{
		FVector Resolved = ObjectiveDef.TargetLocation;
		ResolveTargetLocation(World, Resolved);
		CachedLocation = Resolved;
		bHasCachedLocation = true;
	}
	else
	{
		CachedLocation = ObjectiveDef.TargetLocation;
		bHasCachedLocation = true;
	}
	SetStatus(TEXT("Stay inside the area."));
}

void UADStayInsideAreaObjective::UpdateObjective(float /*DeltaSeconds*/, APawn* PlayerPawn)
{
	if (ObjectiveState != EADMissionObjectiveState::Active || !IsValid(PlayerPawn))
	{
		return;
	}
	const float Radius = FMath::Max(ObjectiveDef.RadiusCM, 1.0f);
	const float DistanceCM = FVector::Dist(PlayerPawn->GetActorLocation(), CachedLocation);
	if (DistanceCM > Radius)
	{
		FailObjective(TEXT("Left the mission area."));
	}
}

//~ WaitForTime -------------------------------------------------------------------

void UADWaitForTimeObjective::Activate(UWorld* World)
{
	Super::Activate(World);
	ElapsedSeconds = 0.0f;
	if (World)
	{
		FVector Resolved = ObjectiveDef.TargetLocation;
		ResolveTargetLocation(World, Resolved);
		CachedLocation = Resolved;
		bHasCachedLocation = true;
	}
	else
	{
		CachedLocation = ObjectiveDef.TargetLocation;
		bHasCachedLocation = true;
	}
}

void UADWaitForTimeObjective::UpdateObjective(float DeltaSeconds, APawn* PlayerPawn)
{
	if (ObjectiveState != EADMissionObjectiveState::Active)
	{
		return;
	}
	const float Required = FMath::Max(ObjectiveDef.DurationSeconds, 0.0f);
	const float Radius = ObjectiveDef.RadiusCM;

	bool bGateSatisfied = true;
	if (Radius > 0.0f)
	{
		if (!IsValid(PlayerPawn))
		{
			return;
		}
		bGateSatisfied = FVector::Dist(PlayerPawn->GetActorLocation(), CachedLocation) <= Radius;
	}
	if (bGateSatisfied)
	{
		ElapsedSeconds += DeltaSeconds;
	}
	SetProgress(Required > 0.0f ? FMath::Clamp(ElapsedSeconds / Required, 0.0f, 1.0f) : 1.0f);
	SetStatus(FString::Printf(TEXT("Wait (%.1fs / %.0fs)."), ElapsedSeconds, Required));
	if (ElapsedSeconds >= Required)
	{
		CompleteObjective();
	}
}

void UADWaitForTimeObjective::ResetObjective()
{
	Super::ResetObjective();
	ElapsedSeconds = 0.0f;
}

//~ CollectVehicle ------------------------------------------------------------------

void UADCollectVehicleObjective::Activate(UWorld* World)
{
	Super::Activate(World);
	CachedWorld = World;
	if (!CachedTargetActor.IsValid() && World && !ObjectiveDef.TargetActorTag.IsNone())
	{
		CachedTargetActor = FindActorWithTag(World, ObjectiveDef.TargetActorTag);
	}
	SetStatus(TEXT("Collect the vehicle."));
}

void UADCollectVehicleObjective::UpdateObjective(float /*DeltaSeconds*/, APawn* PlayerPawn)
{
	if (ObjectiveState != EADMissionObjectiveState::Active)
	{
		return;
	}
	AActor* Target = CachedTargetActor.Get();
	if (!IsValid(Target) && CachedWorld && !ObjectiveDef.TargetActorTag.IsNone())
	{
		Target = FindActorWithTag(CachedWorld, ObjectiveDef.TargetActorTag);
		CachedTargetActor = Target;
	}
	if (!IsValid(Target) || !IsValid(PlayerPawn))
	{
		return;
	}
	if (Target == PlayerPawn)
	{
		CompleteObjective();
		return;
	}
	const float Radius = FMath::Max(ObjectiveDef.RadiusCM, 300.0f);
	const float DistanceCM = FVector::Dist(PlayerPawn->GetActorLocation(), Target->GetActorLocation());
	SetProgress(FMath::Clamp(1.0f - (DistanceCM - Radius) / FMath::Max(DistanceCM, 1.0f), 0.0f, 1.0f));
	SetStatus(FString::Printf(TEXT("Reach the vehicle (%dm)."), FMath::Max(FMath::RoundToInt(DistanceCM / 100.0f), 0)));
	if (DistanceCM <= Radius)
	{
		CompleteObjective();
	}
}

void UADCollectVehicleObjective::ResetObjective()
{
	Super::ResetObjective();
	CachedWorld = nullptr;
}

void UADCollectVehicleObjective::SetTargetActor(AActor* InActor)
{
	CachedTargetActor = InActor;
}
