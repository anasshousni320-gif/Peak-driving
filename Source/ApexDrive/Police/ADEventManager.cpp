// ADEventManager.cpp - Implementation of ADEventManager.
// Location: Source/ApexDrive/Police/ADEventManager.cpp
#include "Police/ADEventManager.h"

#include "ApexDrive.h" // LogApexDrive
#include "Core/ADExternalAgentRegistry.h"
#include "Core/ADPoliceRouteProvider.h"
#include "Police/ADDynamicEvent.h"
#include "Police/ADPoliceConfigDataAsset.h"
#include "Engine/Utils.h" // TActorIterator (one-time discovery only)
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

ADEventManager::ADEventManager()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 1.0f;
}

void ADEventManager::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Prune finished entries the finished-broadcast may have missed.
	for (int32 Index = ActiveEvents.Num() - 1; Index >= 0; --Index)
	{
		AADDynamicEvent* Event = ActiveEvents[Index].Get();
		if (!IsValid(Event) || Event->GetEventState() != EADDynamicEventState::Active)
		{
			ActiveEvents.RemoveAtSwap(Index);
		}
	}

	if (!bEventsEnabled || !PoliceConfig)
	{
		return;
	}
	TimeSinceCheckSeconds += DeltaSeconds;
	if (TimeSinceCheckSeconds >= PoliceConfig->EventCheckIntervalSeconds)
	{
		TimeSinceCheckSeconds = 0.0f;
		UpdateSpawning();
	}
}

ADEventManager* ADEventManager::Get(const UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}
	return Cast<ADEventManager>(UGameplayStatics::GetActorOfClass(World, ADEventManager::StaticClass()));
}

bool ADEventManager::SpawnEventAt(FName EventID, const FVector& Location)
{
	if (!PoliceConfig)
	{
		return false;
	}
	const FADEventDef* Def = nullptr;
	for (const FADEventDef& Candidate : PoliceConfig->EventDefs)
	{
		if (Candidate.EventID == EventID)
		{
			Def = &Candidate;
			break;
		}
	}
	if (!Def || ActiveEvents.Num() >= PoliceConfig->MaxActiveEvents)
	{
		return false;
	}
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AADDynamicEvent* Event = World->SpawnActor<AADDynamicEvent>(Location, FRotator::ZeroRotator, Params);
	if (!IsValid(Event) || !Event->Initialize(*Def, PoliceConfig->BlockerVehicleClass, TrafficRegistry))
	{
		if (IsValid(Event))
		{
			Event->Destroy();
		}
		return false;
	}
	Event->OnEventFinished.AddDynamic(this, &ADEventManager::HandleEventFinished);
	ActiveEvents.Add(Event);
	OnEventStateChanged.Broadcast(EventID, EADDynamicEventState::Active, Def->Type);
	return true;
}

bool ADEventManager::ClearEvent(FName EventID)
{
	for (TObjectPtr<AADDynamicEvent> EventPtr : ActiveEvents)
	{
		if (AADDynamicEvent* Event = EventPtr.Get())
		{
			if (Event->GetEventDef().EventID == EventID && Event->GetEventState() == EADDynamicEventState::Active)
			{
				return Event->CompleteEvent();
			}
		}
	}
	return false;
}

void ADEventManager::ClearAllEvents()
{
	for (TObjectPtr<AADDynamicEvent> EventPtr : ActiveEvents)
	{
		if (AADDynamicEvent* Event = EventPtr.Get())
		{
			if (Event->GetEventState() == EADDynamicEventState::Active)
			{
				Event->CompleteEvent();
			}
		}
	}
	ActiveEvents.Reset();
}

TArray<FADEventTelemetry> ADEventManager::GetActiveEventTelemetry() const
{
	TArray<FADEventTelemetry> Out;
	for (const TObjectPtr<AADDynamicEvent>& EventPtr : ActiveEvents)
	{
		if (const AADDynamicEvent* Event = EventPtr.Get())
		{
			if (Event->GetEventState() == EADDynamicEventState::Active)
			{
				Out.Add(Event->BuildTelemetry());
			}
		}
	}
	return Out;
}

int32 ADEventManager::GetActiveEventCount() const
{
	int32 Count = 0;
	for (const TObjectPtr<AADDynamicEvent>& EventPtr : ActiveEvents)
	{
		if (const AADDynamicEvent* Event = EventPtr.Get())
		{
			if (Event->GetEventState() == EADDynamicEventState::Active)
			{
				++Count;
			}
		}
	}
	return Count;
}

void ADEventManager::BeginPlay()
{
	Super::BeginPlay();

	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!RouteProvider)
			{
				RouteProvider = Cast<IADPoliceRouteProvider>(*It);
			}
			if (!TrafficRegistry)
			{
				TrafficRegistry = Cast<IADExternalAgentRegistry>(*It);
			}
			if (RouteProvider && TrafficRegistry)
			{
				break;
			}
		}
	}
	UE_LOG(LogApexDrive, Log, TEXT("Dynamic event manager ready."));
}

void ADEventManager::EndPlay(EEndPlayReason::Type EndPlayReason)
{
	ClearAllEvents();
	Super::EndPlay(EndPlayReason);
}

void ADEventManager::UpdateSpawning()
{
	if (!PoliceConfig || PoliceConfig->EventDefs.Num() == 0)
	{
		return;
	}
	if (ActiveEvents.Num() >= PoliceConfig->MaxActiveEvents)
	{
		return;
	}
	const FADEventDef* Def = PickEventDef();
	if (!Def)
	{
		return;
	}
	FVector Location = FVector::ZeroVector;
	if (!PickSpawnLocation(Location))
	{
		return;
	}
	SpawnEventAt(Def->EventID, Location);
}

const FADEventDef* ADEventManager::PickEventDef() const
{
	if (!PoliceConfig || PoliceConfig->EventDefs.Num() == 0)
	{
		return nullptr;
	}
	// Round-robin catalogue walk (deterministic coverage, no RNG weight tables
	// to tune this step; weights are the documented extension).
	return &PoliceConfig->EventDefs[NextDefIndex % PoliceConfig->EventDefs.Num()];
}

bool ADEventManager::PickSpawnLocation(FVector& OutLocation) const
{
	const APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(GetWorld(), 0);
	if (!IsValid(PlayerPawn) || !PoliceConfig)
	{
		return false;
	}
	const FVector PlayerLocation = PlayerPawn->GetActorLocation();
	const float Distance = FMath::RandRange(PoliceConfig->EventSpawnMinCM, PoliceConfig->EventSpawnMaxCM);
	const float Angle = FMath::RandRange(0.0f, 2.0f * PI);
	const FVector Guess = PlayerLocation + FVector(FMath::Cos(Angle) * Distance, FMath::Sin(Angle) * Distance, 0.0f);

	// Lane-snapped when a provider exists (events land on roads, not in blocks).
	if (RouteProvider && RouteProvider->GetPatrolPoint(Guess, PoliceConfig->EventSpawnMinCM, OutLocation))
	{
		return true;
	}
	OutLocation = Guess;
	return true;
}

void ADEventManager::HandleEventFinished(FName EventID, bool bSuccess)
{
	for (int32 Index = ActiveEvents.Num() - 1; Index >= 0; --Index)
	{
		AADDynamicEvent* Event = ActiveEvents[Index].Get();
		if (!IsValid(Event) || Event->GetEventDef().EventID == EventID)
		{
			EADDynamicEventType Type = EADDynamicEventType::Roadblock;
			if (IsValid(Event))
			{
				Type = Event->GetEventDef().Type;
			}
			ActiveEvents.RemoveAtSwap(Index);
			OnEventStateChanged.Broadcast(EventID, bSuccess ? EADDynamicEventState::Completed : EADDynamicEventState::Failed, Type);
			++NextDefIndex;
			return;
		}
	}
}
