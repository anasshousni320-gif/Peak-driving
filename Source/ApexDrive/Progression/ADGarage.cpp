// ADGarage.cpp - Implementation of AADGarage.
// Location: Source/ApexDrive/Progression/ADGarage.cpp
#include "Progression/ADGarage.h"

#include "ApexDrive.h" // LogApexDrive
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"

AADGarage::AADGarage()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("GarageRoot"));
}

void AADGarage::BeginPlay()
{
	Super::BeginPlay();
	if (GarageID.IsNone())
	{
		UE_LOG(LogApexDrive, Warning, TEXT("Garage %s has an empty GarageID; save/load cannot address it."), *GetName());
	}
}

AADGarage* AADGarage::FindGarage(const UWorld* World, FName GarageID)
{
	if (!World || GarageID.IsNone())
	{
		return nullptr;
	}
	TArray<AActor*> Garages;
	UGameplayStatics::GetAllActorsOfClass(World, AADGarage::StaticClass(), Garages);
	for (AActor* Garage : Garages)
	{
		if (const AADGarage* Typed = Cast<AADGarage>(Garage))
		{
			if (Typed->GarageID == GarageID)
			{
				return const_cast<AADGarage*>(Typed);
			}
		}
	}
	return nullptr;
}

bool AADGarage::StoreVehicle(FGuid InstanceID, int32 DefaultCapacity)
{
	if (!InstanceID.IsValid() || StoredInstanceIDs.Contains(InstanceID))
	{
		return false;
	}
	if (StoredInstanceIDs.Num() >= GetCapacity(DefaultCapacity))
	{
		UE_LOG(LogApexDrive, Warning, TEXT("Garage %s is full (%d)."),
			*GarageID.ToString(), StoredInstanceIDs.Num());
		return false;
	}
	StoredInstanceIDs.Add(InstanceID);
	OnGarageChanged.Broadcast(GarageID, StoredInstanceIDs.Num());
	return true;
}

bool AADGarage::RetrieveVehicle(FGuid InstanceID)
{
	if (StoredInstanceIDs.Remove(InstanceID) > 0)
	{
		OnGarageChanged.Broadcast(GarageID, StoredInstanceIDs.Num());
		return true;
	}
	return false;
}

bool AADGarage::HoldsVehicle(FGuid InstanceID) const
{
	return StoredInstanceIDs.Contains(InstanceID);
}

int32 AADGarage::GetCapacity(int32 DefaultCapacity) const
{
	return CapacityOverride > 0 ? CapacityOverride : FMath::Max(DefaultCapacity, 1);
}

void AADGarage::LoadStored(const TArray<FGuid>& Stored)
{
	StoredInstanceIDs.Reset();
	for (FGuid ID : Stored)
	{
		if (ID.IsValid() && !StoredInstanceIDs.Contains(ID))
		{
			StoredInstanceIDs.Add(ID);
		}
	}
}
