// ADDynamicEvent.cpp - Implementation of AADDynamicEvent.
// Location: Source/ApexDrive/Police/ADDynamicEvent.cpp
#include "Police/ADDynamicEvent.h"

#include "ApexDrive.h" // LogApexDrive
#include "Core/ADDeveloperSettings.h"
#include "Core/ADExternalAgentRegistry.h"
#include "Core/ADTrafficControllable.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

#if !UE_BUILD_SHIPPING
#include "DrawDebugHelpers.h"
#endif

AADDynamicEvent::AADDynamicEvent()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.5f;
	PrimaryActorTick.bStartWithTickEnabled = false;
}

void AADDynamicEvent::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (EventState != EADDynamicEventState::Active)
	{
		return;
	}
	ElapsedSeconds += DeltaSeconds;

#if !UE_BUILD_SHIPPING
	if (const UADDeveloperSettings* DevSettings = GetDefault<UADDeveloperSettings>())
	{
		if (DevSettings->bShowDebugOverlays)
		{
			DrawDebugSphere(GetWorld(), GetActorLocation(), FMath::Max(EventDef.RadiusCM, 1.0f),
				20, FColor::Orange, false, 0.6f, 0, 3.0f);
		}
	}
#endif

	if (EventDef.DurationSeconds > 0.0f && ElapsedSeconds >= EventDef.DurationSeconds)
	{
		Finish(true);
	}
}

bool AADDynamicEvent::Initialize(const FADEventDef& InDef, TSubclassOf<AActor> BlockerClass, IADExternalAgentRegistry* TrafficRegistry)
{
	if (InDef.EventID.IsNone() || EventState == EADDynamicEventState::Active)
	{
		return false;
	}
	EventDef = InDef;
	CachedRegistry = TrafficRegistry;
	if (EventDef.bBlocksRoad)
	{
		SpawnBlockers(BlockerClass);
	}
	EventState = EADDynamicEventState::Active;
	ElapsedSeconds = 0.0f;
	SetActorTickEnabled(true);
	UE_LOG(LogApexDrive, Log, TEXT("Dynamic event %s started (type %d, blockers %d)."),
		*EventDef.EventID.ToString(), static_cast<int32>(EventDef.Type), Blockers.Num());
	return true;
}

bool AADDynamicEvent::CompleteEvent()
{
	if (EventState != EADDynamicEventState::Active)
	{
		return false;
	}
	Finish(true);
	return true;
}

FADEventTelemetry AADDynamicEvent::BuildTelemetry() const
{
	FADEventTelemetry T;
	T.EventID = EventDef.EventID;
	T.Type = EventDef.Type;
	T.State = EventState;
	T.ElapsedSeconds = ElapsedSeconds;
	T.RemainingSeconds = EventDef.DurationSeconds > 0.0f
		? FMath::Max(EventDef.DurationSeconds - ElapsedSeconds, 0.0f) : -1.0f;
	return T;
}

void AADDynamicEvent::BeginPlay()
{
	Super::BeginPlay();
}

void AADDynamicEvent::EndPlay(EEndPlayReason::Type EndPlayReason)
{
	ClearBlockers();
	Super::EndPlay(EndPlayReason);
}

void AADDynamicEvent::SpawnBlockers(TSubclassOf<AActor> BlockerClass)
{
	UWorld* World = GetWorld();
	if (!World || !BlockerClass)
	{
		if (EventDef.bBlocksRoad)
		{
			UE_LOG(LogApexDrive, Warning, TEXT("Event %s blocks the road but no blocker class is set."),
				*EventDef.EventID.ToString());
		}
		return;
	}
	const int32 Count = FMath::Clamp(EventDef.BlockerCount, 0, 4);
	const FVector Center = GetActorLocation();
	for (int32 i = 0; i < Count; ++i)
	{
		// Lateral line across the road (heading-agnostic: event yaw orients it).
		const FVector Offset = GetActorRightVector() * ((static_cast<float>(i) - (Count - 1) * 0.5f) * 400.0f);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		AActor* Blocker = World->SpawnActor<AActor>(BlockerClass, Center + Offset, GetActorRotation(), Params);
		if (!IsValid(Blocker) || !Cast<IADTrafficControllable>(Blocker))
		{
			if (IsValid(Blocker))
			{
				Blocker->Destroy();
			}
			continue;
		}
		Blockers.Add(Blocker);
		if (CachedRegistry)
		{
			CachedRegistry->RegisterExternalAgent(Blocker);
		}
	}
}

void AADDynamicEvent::ClearBlockers()
{
	for (TObjectPtr<AActor> Blocker : Blockers)
	{
		if (AActor* Actor = Blocker.Get())
		{
			if (CachedRegistry)
			{
				CachedRegistry->UnregisterExternalAgent(Actor);
			}
			Actor->Destroy();
		}
	}
	Blockers.Reset();
}

void AADDynamicEvent::Finish(bool bSuccess)
{
	if (EventState != EADDynamicEventState::Active)
	{
		return;
	}
	EventState = bSuccess ? EADDynamicEventState::Completed : EADDynamicEventState::Failed;
	SetActorTickEnabled(false);
	ClearBlockers();
	OnEventFinished.Broadcast(EventDef.EventID, bSuccess);
	Destroy();
}
