// ADPedestrianManager.cpp - Implementation of AADPedestrianManager.
// Location: Source/ApexDrive/Atmosphere/ADPedestrianManager.cpp
#include "Atmosphere/ADPedestrianManager.h"

#include "ApexDrive.h" // LogApexDrive
#include "Core/ADPoliceRouteProvider.h"
#include "Atmosphere/ADAtmosphereConfigDataAsset.h"
#include "Atmosphere/ADPedestrian.h"
#include "Engine/Utils.h" // TActorIterator (one-time discovery only)
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	/** Spawns per manager tick (limits spikes). */
	constexpr int32 ADPedSpawnsPerTick = 2;
	/** Crossing-route probability. */
	constexpr float ADPedCrossChance = 0.3f;
}

AADPedestrianManager::AADPedestrianManager()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 1.0f;
}

void AADPedestrianManager::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bPedestriansEnabled || !AtmosphereConfig)
	{
		return;
	}
	FVector PlayerLocation = GetActorLocation();
	if (!GetPlayerLocation(PlayerLocation))
	{
		return;
	}
	UpdatePopulation(PlayerLocation);
	UpdateSpawning(PlayerLocation);
}

AADPedestrianManager* AADPedestrianManager::Get(const UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}
	return Cast<AADPedestrianManager>(UGameplayStatics::GetActorOfClass(World, AADPedestrianManager::StaticClass()));
}

void AADPedestrianManager::SetDensityTarget(int32 TargetCount)
{
	DensityTarget = FMath::Clamp(TargetCount, 0, AtmosphereConfig ? AtmosphereConfig->MaxPedestrians : 0);
}

int32 AADPedestrianManager::GetPedestrianCount() const
{
	int32 Count = 0;
	for (const TObjectPtr<AADPedestrian>& Ped : ActivePeds)
	{
		if (IsValid(Ped.Get()))
		{
			++Count;
		}
	}
	return Count;
}

void AADPedestrianManager::BeginPlay()
{
	Super::BeginPlay();
	ResolveRouteProvider();
	if (AtmosphereConfig)
	{
		FString ConfigError;
		if (!AtmosphereConfig->ValidateConfig(ConfigError))
		{
			UE_LOG(LogApexDrive, Warning, TEXT("Atmosphere config invalid: %s"), *ConfigError);
		}
	}
	UE_LOG(LogApexDrive, Log, TEXT("Pedestrian manager ready."));
}

void AADPedestrianManager::EndPlay(EEndPlayReason::Type EndPlayReason)
{
	for (TObjectPtr<AADPedestrian>& Ped : ActivePeds)
	{
		if (AADPedestrian* P = Ped.Get())
		{
			P->Destroy();
		}
	}
	ActivePeds.Reset();
	Super::EndPlay(EndPlayReason);
}

void AADPedestrianManager::UpdateSpawning(const FVector& PlayerLocation)
{
	if (!AtmosphereConfig || AtmosphereConfig->PedestrianTypes.Num() == 0)
	{
		return;
	}
	const int32 Cap = AtmosphereConfig->MaxPedestrians;
	int32 LiveCount = GetPedestrianCount();
	for (int32 n = 0; n < ADPedSpawnsPerTick && LiveCount < DensityTarget && LiveCount < Cap; ++n)
	{
		const FADPedestrianType* Type = PickType();
		if (!Type || !Type->PawnClass)
		{
			return;
		}
		FVector SpawnPoint = PlayerLocation + FVector(AtmosphereConfig->PedSpawnMinCM, 0.0f, 100.0f);
		if (RouteProvider)
		{
			FVector LanePoint = FVector::ZeroVector;
			if (RouteProvider->GetPatrolPoint(PlayerLocation,
				AtmosphereConfig->PedSpawnMaxCM, LanePoint))
			{
				const float Dist = FVector::Dist(LanePoint, PlayerLocation);
				if (Dist >= AtmosphereConfig->PedSpawnMinCM)
				{
					SpawnPoint = LanePoint + FVector(0.0f, 0.0f, 100.0f);
				}
			}
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		AADPedestrian* Ped = GetWorld()->SpawnActor<AADPedestrian>(Type->PawnClass, SpawnPoint, FRotator::ZeroRotator, Params);
		if (!IsValid(Ped))
		{
			return;
		}
		Ped->WalkSpeedCMs = Type->WalkSpeedCMs;
		ActivePeds.Add(Ped);
		++LiveCount;
		AssignRoute(Ped);
	}
}

void AADPedestrianManager::UpdatePopulation(const FVector& PlayerLocation)
{
	if (!AtmosphereConfig)
	{
		return;
	}
	// Live count hoisted: GetPedestrianCount walks the array, so the loop
	// maintains its own counter instead of re-scanning per idler.
	int32 LiveCount = GetPedestrianCount();
	for (int32 Index = ActivePeds.Num() - 1; Index >= 0; --Index)
	{
		AADPedestrian* Ped = ActivePeds[Index].Get();
		if (!IsValid(Ped))
		{
			ActivePeds.RemoveAtSwap(Index);
			continue;
		}
		if (FVector::Dist(Ped->GetActorLocation(), PlayerLocation) > AtmosphereConfig->PedDespawnCM)
		{
			Ped->Destroy();
			ActivePeds.RemoveAtSwap(Index);
			--LiveCount;
			continue;
		}
		// Over target: retire idlers first (walkers finish their legs).
		if (Ped->IsIdle())
		{
			if (LiveCount > FMath::Max(DensityTarget, 0))
			{
				Ped->Destroy();
				ActivePeds.RemoveAtSwap(Index);
				--LiveCount;
				continue;
			}
			AssignRoute(Ped);
		}
	}
}

const FADPedestrianType* AADPedestrianManager::PickType() const
{
	if (!AtmosphereConfig || AtmosphereConfig->PedestrianTypes.Num() == 0)
	{
		return nullptr;
	}
	float Total = 0.0f;
	for (const FADPedestrianType& Type : AtmosphereConfig->PedestrianTypes)
	{
		Total += FMath::Max(Type.RelativeWeight, 0.0f);
	}
	if (Total <= 0.0f)
	{
		return nullptr;
	}
	float Roll = FMath::RandRange(0.0f, Total);
	for (const FADPedestrianType& Type : AtmosphereConfig->PedestrianTypes)
	{
		Roll -= FMath::Max(Type.RelativeWeight, 0.0f);
		if (Roll <= 0.0f)
		{
			return &Type;
		}
	}
	return &AtmosphereConfig->PedestrianTypes.Last();
}

void AADPedestrianManager::AssignRoute(AADPedestrian* Ped)
{
	if (!IsValid(Ped))
	{
		return;
	}
	const FVector Start = Ped->GetActorLocation();
	FVector Final = Start + FVector(5000.0f, 0.0f, 0.0f);
	if (RouteProvider)
	{
		RouteProvider->GetPatrolPoint(Start, 12000.0f, Final);
	}
	if (RouteProvider && FMath::FRand() < ADPedCrossChance)
	{
		// Crossing route: cut across the corridor midway, then continue.
		const FVector Leg = (Final - Start).GetSafeNormal2D();
		const FVector Side(-Leg.Y, Leg.X, 0.0f);
		const FVector Cross = Start + Leg * 1500.0f + Side * 600.0f;
		Ped->WalkRoute({ Cross, Final }, true);
	}
	else
	{
		Ped->WalkRoute({ Final }, false);
	}
}

bool AADPedestrianManager::GetPlayerLocation(FVector& OutLocation) const
{
	if (const APawn* Pawn = UGameplayStatics::GetPlayerPawn(GetWorld(), 0))
	{
		OutLocation = Pawn->GetActorLocation();
		return true;
	}
	return false;
}

IADPoliceRouteProvider* AADPedestrianManager::ResolveRouteProvider()
{
	if (RouteProvider || !GetWorld())
	{
		return RouteProvider;
	}
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (IADPoliceRouteProvider* Provider = Cast<IADPoliceRouteProvider>(*It))
		{
			RouteProvider = Provider;
			break;
		}
	}
	return RouteProvider;
}
