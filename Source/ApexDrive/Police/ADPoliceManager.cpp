// ADPoliceManager.cpp - Implementation of AADPoliceManager.
// Location: Source/ApexDrive/Police/ADPoliceManager.cpp
#include "Police/ADPoliceManager.h"

#include "ApexDrive.h" // LogApexDrive
#include "Core/ADDeveloperSettings.h"
#include "Core/ADExternalAgentRegistry.h"
#include "Core/ADPoliceRouteProvider.h"
#include "Core/ADTrafficControllable.h"
#include "Police/ADPoliceConfigDataAsset.h"
#include "Police/ADPoliceControllerComponent.h"
#include "Police/ADWantedSystem.h"
#include "Engine/Utils.h" // TActorIterator (one-time discovery only)
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

#if !UE_BUILD_SHIPPING
#include "DrawDebugHelpers.h"
#endif

AADPoliceManager::AADPoliceManager()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.5f;
}

void AADPoliceManager::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bPoliceEnabled || !IsValid(WantedSystem) || !PoliceConfig)
	{
		return;
	}

	APawn* PlayerPawn = nullptr;
	GetPlayerPawn(PlayerPawn);

	bool bAnyVisible = false;
	if (IsValid(PlayerPawn))
	{
		for (const FADPoliceEntry& Entry : ActivePolice)
		{
			if (UADPoliceControllerComponent* Controller = Entry.Controller.Get())
			{
				if (Controller->SensePlayer(PlayerPawn))
				{
					bAnyVisible = true;
					break;
				}
			}
		}
		if (bAnyVisible)
		{
			WantedSystem->AddHeat(PoliceConfig->DetectHeatPerSecond * DeltaSeconds);
		}
	}

	WantedSystem->Update(DeltaSeconds, bAnyVisible);

	UpdateAssignment(PlayerPawn);
	UpdateSpawning(PlayerPawn);
	UpdateDespawning(PlayerPawn);
	BroadcastPursuitIfChanged();
	DrawDebugViews(PlayerPawn);
}

AADPoliceManager* AADPoliceManager::Get(const UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}
	return Cast<AADPoliceManager>(UGameplayStatics::GetActorOfClass(World, AADPoliceManager::StaticClass()));
}

void AADPoliceManager::ReportIncident(const FADIncidentReport& Report)
{
	if (!IsValid(WantedSystem))
	{
		return;
	}
	WantedSystem->ReportIncident(Report);

	// Player incidents pull the nearest patrol unit to investigate.
	if (Report.bPlayerInvolved && Report.HeatAmount > 0.0f)
	{
		float BestDist = 1e12f;
		UADPoliceControllerComponent* Best = nullptr;
		for (const FADPoliceEntry& Entry : ActivePolice)
		{
			UADPoliceControllerComponent* Controller = Entry.Controller.Get();
			AActor* Actor = Entry.Actor.Get();
			if (!IsValid(Controller) || !IsValid(Actor))
			{
				continue;
			}
			if (Controller->GetPoliceState() != EADPoliceState::Patrol)
			{
				continue;
			}
			const float Dist = FVector::Dist(Actor->GetActorLocation(), Report.Location);
			if (Dist < BestDist)
			{
				BestDist = Dist;
				Best = Controller;
			}
		}
		if (Best)
		{
			Best->InvestigateAt(Report.Location);
		}
	}
}

void AADPoliceManager::ForceWanted(float HeatAmount)
{
	if (IsValid(WantedSystem))
	{
		WantedSystem->ForceHeat(HeatAmount);
	}
}

void AADPoliceManager::ResetPolice()
{
	for (int32 Index = ActivePolice.Num() - 1; Index >= 0; --Index)
	{
		RemoveUnit(Index);
	}
	if (IsValid(WantedSystem))
	{
		WantedSystem->ResetWanted();
	}
	LastBroadcastPursuers = -1;
}

FADPoliceTelemetry AADPoliceManager::GetPoliceTelemetry() const
{
	FADPoliceTelemetry T;
	if (IsValid(WantedSystem))
	{
		T.WantedState = WantedSystem->GetWantedState();
		T.WantedLevel = WantedSystem->GetWantedLevel();
		T.Heat = WantedSystem->GetHeat();
	}
	T.ActivePolice = ActivePolice.Num();
	T.ActivePursuers = CountPursuers();
	return T;
}

EADWantedState AADPoliceManager::GetWantedState() const
{
	return IsValid(WantedSystem) ? WantedSystem->GetWantedState() : EADWantedState::Clear;
}

int32 AADPoliceManager::GetWantedLevel() const
{
	return IsValid(WantedSystem) ? WantedSystem->GetWantedLevel() : 0;
}

void AADPoliceManager::BeginPlay()
{
	Super::BeginPlay();

	WantedSystem = NewObject<UADWantedSystem>(this);
	if (PoliceConfig)
	{
		FString ConfigError;
		if (!PoliceConfig->ValidateConfig(ConfigError))
		{
			UE_LOG(LogApexDrive, Warning, TEXT("Police config invalid: %s"), *ConfigError);
		}
		WantedSystem->Initialize(PoliceConfig->WantedLevels, PoliceConfig->SuspicionThreshold, PoliceConfig->ClearCooldownSeconds);
	}
	else
	{
		UE_LOG(LogApexDrive, Warning, TEXT("Police manager %s has no PoliceConfig; wanted system stays Clear."), *GetName());
		WantedSystem->Initialize(TArray<FADWantedLevelDef>(), 10.0f, 8.0f);
	}

	ResolveRouteProvider();
	ResolveTrafficRegistry();

	// Standing patrol: seeded once, topped up by the spawn stage.
	APawn* PlayerPawn = nullptr;
	GetPlayerPawn(PlayerPawn);
	const FVector Near = IsValid(PlayerPawn) ? PlayerPawn->GetActorLocation() : GetActorLocation();
	const int32 PatrolTarget = PoliceConfig ? PoliceConfig->PatrolCount : 2;
	for (int32 i = 0; i < PatrolTarget; ++i)
	{
		SpawnPoliceUnit(Near);
	}

	UE_LOG(LogApexDrive, Log, TEXT("Police manager ready (%d units)."), ActivePolice.Num());
}

void AADPoliceManager::EndPlay(EEndPlayReason::Type EndPlayReason)
{
	ResetPolice();
	Super::EndPlay(EndPlayReason);
}

void AADPoliceManager::UpdateDetection(float /*DeltaSeconds*/, APawn* /*PlayerPawn*/)
{
	// Detection polling is inlined in Tick (single pass over units); kept as a
	// named stage for symmetry with the traffic manager pipeline.
}

void AADPoliceManager::UpdateAssignment(APawn* PlayerPawn)
{
	if (!IsValid(WantedSystem))
	{
		return;
	}
	const int32 Budget = WantedSystem->GetMaxPursuers();
	const bool bWanted = Budget > 0 && IsValid(PlayerPawn);

	// Nearest-first pursuer selection (units sorted by distance each tick; N is tiny).
	TArray<int32> Order;
	for (int32 i = 0; i < ActivePolice.Num(); ++i)
	{
		Order.Add(i);
	}
	if (IsValid(PlayerPawn))
	{
		const FVector PlayerLocation = PlayerPawn->GetActorLocation();
		Order.Sort([this, PlayerLocation](int32 A, int32 B)
		{
			const AActor* ActorA = ActivePolice.IsValidIndex(A) ? ActivePolice[A].Actor.Get() : nullptr;
			const AActor* ActorB = ActivePolice.IsValidIndex(B) ? ActivePolice[B].Actor.Get() : nullptr;
			const float DistA = IsValid(ActorA) ? FVector::Dist(ActorA->GetActorLocation(), PlayerLocation) : 1e12f;
			const float DistB = IsValid(ActorB) ? FVector::Dist(ActorB->GetActorLocation(), PlayerLocation) : 1e12f;
			return DistA < DistB;
		});
	}

	int32 Assigned = 0;
	for (int32 Index : Order)
	{
		if (!ActivePolice.IsValidIndex(Index))
		{
			continue;
		}
		UADPoliceControllerComponent* Controller = ActivePolice[Index].Controller.Get();
		if (!IsValid(Controller))
		{
			continue;
		}
		const EADPoliceState State = Controller->GetPoliceState();
		if (bWanted && Assigned < Budget)
		{
			if (State == EADPoliceState::Patrol || State == EADPoliceState::Investigate
				|| State == EADPoliceState::Returning || State == EADPoliceState::Search)
			{
				Controller->Pursue(PlayerPawn);
			}
			if (Controller->GetPoliceState() == EADPoliceState::Pursuit)
			{
				++Assigned;
			}
		}
		else if (!bWanted && (State == EADPoliceState::Pursuit || State == EADPoliceState::Search))
		{
			// Heat gone: search the last-known point, then drift back to patrol.
			if (IsValid(PlayerPawn))
			{
				Controller->SearchAt(PlayerPawn->GetActorLocation());
			}
			else
			{
				Controller->ReturnToPatrol();
			}
		}
	}
}

void AADPoliceManager::UpdateSpawning(APawn* PlayerPawn)
{
	if (!bPoliceEnabled || !PoliceConfig || !IsValid(PlayerPawn))
	{
		return;
	}
	const int32 WantedCount = (WantedSystem->GetWantedState() == EADWantedState::Wanted
		|| WantedSystem->GetWantedState() == EADWantedState::Search)
		? WantedSystem->GetMaxPursuers() + 1 : PoliceConfig->PatrolCount;
	const int32 Target = FMath::Min(WantedCount, PoliceConfig->MaxActivePolice);
	if (ActivePolice.Num() < Target)
	{
		SpawnPoliceUnit(PlayerPawn->GetActorLocation());
	}
}

void AADPoliceManager::UpdateDespawning(APawn* PlayerPawn)
{
	if (!PoliceConfig)
	{
		return;
	}
	const FVector PlayerLocation = IsValid(PlayerPawn) ? PlayerPawn->GetActorLocation() : GetActorLocation();
	const bool bClear = !IsValid(WantedSystem) || WantedSystem->GetWantedState() == EADWantedState::Clear;

	for (int32 Index = ActivePolice.Num() - 1; Index >= 0; --Index)
	{
		AActor* Actor = ActivePolice[Index].Actor.Get();
		UADPoliceControllerComponent* Controller = ActivePolice[Index].Controller.Get();
		if (!IsValid(Actor) || !IsValid(Controller))
		{
			ActivePolice.RemoveAtSwap(Index);
			continue;
		}
		const float Dist = FVector::Dist(Actor->GetActorLocation(), PlayerLocation);
		const bool bTooFar = Dist > PoliceConfig->DespawnDistanceCM;
		const bool bSurplus = bClear && ActivePolice.Num() > PoliceConfig->PatrolCount
			&& Controller->GetPoliceState() == EADPoliceState::Patrol;
		if (bTooFar || bSurplus)
		{
			RemoveUnit(Index);
		}
	}
}

bool AADPoliceManager::GetPlayerPawn(APawn*& OutPawn) const
{
	OutPawn = UGameplayStatics::GetPlayerPawn(GetWorld(), 0);
	return IsValid(OutPawn);
}

IADPoliceRouteProvider* AADPoliceManager::ResolveRouteProvider()
{
	if (RouteProvider)
	{
		return RouteProvider;
	}
	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (IADPoliceRouteProvider* Provider = Cast<IADPoliceRouteProvider>(*It))
			{
				RouteProvider = Provider;
				break;
			}
		}
	}
	return RouteProvider;
}

IADExternalAgentRegistry* AADPoliceManager::ResolveTrafficRegistry()
{
	if (TrafficRegistry)
	{
		return TrafficRegistry;
	}
	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (IADExternalAgentRegistry* Registry = Cast<IADExternalAgentRegistry>(*It))
			{
				TrafficRegistry = Registry;
				break;
			}
		}
	}
	return TrafficRegistry;
}

UADPoliceControllerComponent* AADPoliceManager::SpawnPoliceUnit(const FVector& NearLocation)
{
	if (!PoliceConfig || !PoliceConfig->PoliceVehicleClass)
	{
		return nullptr;
	}
	if (ActivePolice.Num() >= PoliceConfig->MaxActivePolice)
	{
		return nullptr;
	}
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	FVector SpawnPoint = NearLocation;
	if (RouteProvider)
	{
		RouteProvider->GetPatrolPoint(NearLocation, PoliceConfig->SpawnDistanceCM, SpawnPoint);
	}
	else
	{
		const float Angle = FMath::RandRange(0.0f, 2.0f * PI);
		SpawnPoint += FVector(FMath::Cos(Angle) * PoliceConfig->SpawnDistanceCM, FMath::Sin(Angle) * PoliceConfig->SpawnDistanceCM, 200.0f);
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	AActor* Unit = World->SpawnActor<AActor>(PoliceConfig->PoliceVehicleClass, SpawnPoint, FRotator::ZeroRotator, Params);
	IADTrafficControllable* Controllable = Cast<IADTrafficControllable>(Unit);
	if (!IsValid(Unit) || !Controllable)
	{
		if (IsValid(Unit))
		{
			Unit->Destroy();
		}
		UE_LOG(LogApexDrive, Warning, TEXT("Police class %s does not implement IADTrafficControllable; skipped."),
			PoliceConfig->PoliceVehicleClass ? *PoliceConfig->PoliceVehicleClass->GetName() : TEXT("?"));
		return nullptr;
	}

	UADPoliceControllerComponent* Controller = NewObject<UADPoliceControllerComponent>(Unit);
	if (!Controller)
	{
		Unit->Destroy();
		return nullptr;
	}
	Controller->RegisterComponent();
	Controller->Configure(PoliceConfig, RouteProvider);
	Controller->OnTargetLost.AddDynamic(this, &AADPoliceManager::HandleUnitTargetLost);
	Controller->AssignPatrol();

	FADPoliceEntry Entry;
	Entry.Actor = Unit;
	Entry.Controller = Controller;
	ActivePolice.Add(Entry);

	if (TrafficRegistry)
	{
		TrafficRegistry->RegisterExternalAgent(Unit);
	}
	UE_LOG(LogApexDrive, Log, TEXT("Police unit spawned (%d active)."), ActivePolice.Num());
	return Controller;
}

void AADPoliceManager::RemoveUnit(int32 Index)
{
	if (!ActivePolice.IsValidIndex(Index))
	{
		return;
	}
	if (AActor* Actor = ActivePolice[Index].Actor.Get())
	{
		if (TrafficRegistry)
		{
			TrafficRegistry->UnregisterExternalAgent(Actor);
		}
		Actor->Destroy();
	}
	ActivePolice.RemoveAtSwap(Index);
}

int32 AADPoliceManager::CountPursuers() const
{
	int32 Count = 0;
	for (const FADPoliceEntry& Entry : ActivePolice)
	{
		if (const UADPoliceControllerComponent* Controller = Entry.Controller.Get())
		{
			if (Controller->GetPoliceState() == EADPoliceState::Pursuit)
			{
				++Count;
			}
		}
	}
	return Count;
}

void AADPoliceManager::BroadcastPursuitIfChanged()
{
	const int32 Pursuers = CountPursuers();
	const bool bActive = Pursuers > 0;
	if (bActive != bLastBroadcastPursuit || Pursuers != LastBroadcastPursuers)
	{
		bLastBroadcastPursuit = bActive;
		LastBroadcastPursuers = Pursuers;
		OnPursuitChanged.Broadcast(bActive, Pursuers);
	}
}

void AADPoliceManager::HandleUnitTargetLost(UADPoliceControllerComponent* Controller)
{
	if (!IsValid(Controller))
	{
		return;
	}
	AActor* Owner = Controller->GetOwner();
	Controller->SearchAt(IsValid(Owner) ? Owner->GetActorLocation() : FVector::ZeroVector);
}

void AADPoliceManager::DrawDebugViews(APawn* PlayerPawn) const
{
#if UE_BUILD_SHIPPING
	return;
#else
	const UADDeveloperSettings* DevSettings = GetDefault<UADDeveloperSettings>();
	if (!DevSettings || !DevSettings->bShowDebugOverlays || !PoliceConfig)
	{
		return;
	}
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	for (const FADPoliceEntry& Entry : ActivePolice)
	{
		const AActor* Actor = Entry.Actor.Get();
		const UADPoliceControllerComponent* Controller = Entry.Controller.Get();
		if (!IsValid(Actor) || !IsValid(Controller))
		{
			continue;
		}
		const FVector Loc = Actor->GetActorLocation();
		if (bDrawDetection)
		{
			DrawDebugSphere(World, Loc, PoliceConfig->SightRadiusCM, 16, FColor::Blue, false, 0.6f, 0, 2.0f);
		}
		if (bDrawPursuit && IsValid(PlayerPawn)
			&& Controller->GetPoliceState() == EADPoliceState::Pursuit)
		{
			DrawDebugLine(World, Loc, PlayerPawn->GetActorLocation(), FColor::Red, false, 0.6f, 0, 3.0f);
		}
	}
#endif
}
