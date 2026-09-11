// ADGarageCoordinator.cpp - Implementation of AADGarageCoordinator.
// Location: Source/ApexDrive/Gameplay/ADGarageCoordinator.cpp
#include "Gameplay/ADGarageCoordinator.h"

#include "ApexDrive.h" // LogApexDrive
#include "Core/ADPlayerController.h"
#include "Core/ADVehicleModifiers.h"
#include "Progression/ADProgressionManager.h"
#include "Progression/ADGarage.h"
#include "Vehicles/ADVehicle.h"
#include "Components/MeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	/** Vector parameter painted on every mesh slot (materials without it are skipped). */
	const TCHAR* ADPaintParameterName = TEXT("PaintColor");
}

AADGarageCoordinator::AADGarageCoordinator()
{
	PrimaryActorTick.bCanEverTick = false;
}

bool AADGarageCoordinator::SpawnActiveVehicleAtGarage(FName GarageID)
{
	AADProgressionManager* Manager = ProgressionManager.Get();
	AADGarage* Garage = AADGarage::FindGarage(GetWorld(), GarageID);
	if (!IsValid(Manager) || !Garage || !Manager->GetOwnership())
	{
		return false;
	}
	const FGuid ActiveID = Manager->GetOwnership()->GetActiveInstanceID();
	if (!ActiveID.IsValid())
	{
		return false;
	}
	FString Error;
	if (!Manager->RetrieveVehicleFromGarage(GarageID, ActiveID, Error) && !Garage->HoldsVehicle(ActiveID))
	{
		// Not stored: spawn trackside at the garage pad directly.
		AActor* Pawn = SpawnInstance(ActiveID, Garage->GetActorTransform());
		return IsValid(Pawn);
	}
	return true; // Stored path spawns through the retrieve handler.
}

void AADGarageCoordinator::BeginPlay()
{
	Super::BeginPlay();
	if (AADProgressionManager* Manager = AADProgressionManager::Get(GetWorld()))
	{
		ProgressionManager = Manager;
		Manager->OnVehicleStored.AddDynamic(this, &AADGarageCoordinator::HandleVehicleStored);
		Manager->OnVehicleRetrieved.AddDynamic(this, &AADGarageCoordinator::HandleVehicleRetrieved);
	}
}

void AADGarageCoordinator::EndPlay(EEndPlayReason::Type EndPlayReason)
{
	if (AADProgressionManager* Manager = ProgressionManager.Get())
	{
		Manager->OnVehicleStored.RemoveDynamic(this, &AADGarageCoordinator::HandleVehicleStored);
		Manager->OnVehicleRetrieved.RemoveDynamic(this, &AADGarageCoordinator::HandleVehicleRetrieved);
	}
	ProgressionManager = nullptr;
	LivePawns.Reset();
	Super::EndPlay(EndPlayReason);
}

void AADGarageCoordinator::HandleVehicleStored(FName /*GarageID*/, FGuid InstanceID)
{
	if (TObjectPtr<AActor>* Found = LivePawns.Find(InstanceID))
	{
		if (AActor* Pawn = Found->Get())
		{
			Pawn->Destroy();
		}
		LivePawns.Remove(InstanceID);
	}
}

void AADGarageCoordinator::HandleVehicleRetrieved(FName GarageID, FGuid InstanceID)
{
	AADGarage* Garage = AADGarage::FindGarage(GetWorld(), GarageID);
	FTransform SpawnTransform = FTransform::Identity;
	if (Garage)
	{
		SpawnTransform = Garage->GetActorTransform();
		SpawnTransform.AddToTranslation(Garage->GetActorForwardVector() * 400.0f + FVector(0.0f, 0.0f, 80.0f));
	}
	else if (APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(GetWorld(), 0))
	{
		SpawnTransform = PlayerPawn->GetActorTransform();
	}
	AActor* Pawn = SpawnInstance(InstanceID, SpawnTransform);
	if (IsValid(Pawn))
	{
		ApplyLoadout(Pawn, InstanceID);
		PossessSpawned(Pawn);
	}
}

AActor* AADGarageCoordinator::SpawnInstance(FGuid InstanceID, const FTransform& SpawnTransform)
{
	AADProgressionManager* Manager = ProgressionManager.Get();
	if (!IsValid(Manager) || !InstanceID.IsValid())
	{
		return nullptr;
	}
	FADOwnedVehicle Record;
	if (!Manager->GetOwnership()->GetOwnedVehicle(InstanceID, Record))
	{
		return nullptr;
	}
	TSubclassOf<AActor> PawnClass;
	if (!Manager->GetVehiclePawnClass(Record.VehicleID, PawnClass) || !PawnClass)
	{
		UE_LOG(LogApexDrive, Warning, TEXT("Spawn failed: no pawn class for vehicle %s."), *Record.VehicleID.ToString());
		return nullptr;
	}
	// One live pawn per instance: replace any stale mapping first.
	HandleVehicleStored(NAME_None, InstanceID);

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	AActor* Pawn = GetWorld()->SpawnActor<AActor>(PawnClass, SpawnTransform, Params);
	if (IsValid(Pawn))
	{
		LivePawns.Add(InstanceID, Pawn);
		UE_LOG(LogApexDrive, Log, TEXT("Spawned owned vehicle %s (%s)."),
			*Record.VehicleID.ToString(), *InstanceID.ToString());
	}
	return Pawn;
}

void AADGarageCoordinator::ApplyLoadout(AActor* Pawn, FGuid InstanceID)
{
	AADProgressionManager* Manager = ProgressionManager.Get();
	if (!IsValid(Pawn) || !IsValid(Manager))
	{
		return;
	}
	// Performance: combined upgrade modifiers through the Core interface.
	if (IADStatModifiable* Modifiable = Cast<IADStatModifiable>(Pawn))
	{
		const FADVehicleStatModifiers Modifiers = Manager->GetCombinedModifiers(InstanceID);
		if (Modifiers.IsStock())
		{
			Modifiable->ClearStatModifiers();
		}
		else
		{
			Modifiable->ApplyStatModifiers(Modifiers);
		}
	}
	// Visual: paint every mesh slot exposing the PaintColor parameter.
	FADVehicleCustomization Custom;
	if (Manager->GetCustomization()->GetCustomization(InstanceID, Custom))
	{
		TArray<UMeshComponent*> Meshes;
		Pawn->GetComponents<UMeshComponent>(Meshes);
		for (UMeshComponent* Mesh : Meshes)
		{
			for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
			{
				UMaterialInstanceDynamic* MID = Mesh->CreateDynamicMaterialInstance(Slot);
				if (MID)
				{
					MID->SetVectorParameterValue(ADPaintParameterName, Custom.PaintColor);
				}
			}
		}
	}
}

void AADGarageCoordinator::PossessSpawned(AActor* Pawn)
{
	APawn* VehiclePawn = Cast<APawn>(Pawn);
	AADVehicle* Vehicle = Cast<AADVehicle>(Pawn);
	if (!VehiclePawn || !Vehicle)
	{
		return;
	}
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0))
	{
		if (AADPlayerController* ADPC = Cast<AADPlayerController>(PC))
		{
			ADPC->PossessVehicle(Vehicle);
		}
	}
}
