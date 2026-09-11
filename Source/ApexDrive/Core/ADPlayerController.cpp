// ADPlayerController.cpp - Implementation of AADPlayerController.
// Location: Source/ApexDrive/Core/ADPlayerController.cpp
#include "Core/ADPlayerController.h"

#include "ApexDrive.h" // LogApexDrive
#include "Core/ADDeveloperSettings.h"
#include "Vehicles/ADVehicle.h"

AADPlayerController::AADPlayerController()
{
	// Driving game: no mouse cursor by default. UI will own this setting when
	// menus exist (Source/ApexDrive/UI/).
	bShowMouseCursor = false;
}

void AADPlayerController::BeginPlay()
{
	Super::BeginPlay();

	UE_LOG(LogApexDrive, Log, TEXT("ApexDrive: player controller active."));
}

void AADPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	// Wire the exit relay when the pawn is one of ours.
	if (AADVehicle* Vehicle = Cast<AADVehicle>(InPawn))
	{
		PossessedVehicle = Vehicle;
		Vehicle->OnExitVehicleRequested.AddDynamic(this, &AADPlayerController::HandleVehicleExitRequested);
		UE_LOG(LogApexDrive, Log, TEXT("Player controller possessed vehicle %s."), *Vehicle->GetName());
	}
}

void AADPlayerController::OnUnPossess()
{
	if (AADVehicle* Vehicle = PossessedVehicle.Get())
	{
		// The vehicle clears its own input in UnPossessed(); we only detach.
		Vehicle->OnExitVehicleRequested.RemoveDynamic(this, &AADPlayerController::HandleVehicleExitRequested);
		UE_LOG(LogApexDrive, Log, TEXT("Player controller unpossessed vehicle %s."), *Vehicle->GetName());
	}
	PossessedVehicle = nullptr;

	Super::OnUnPossess();
}

void AADPlayerController::PossessVehicle(AADVehicle* Vehicle)
{
	if (!Vehicle)
	{
		UE_LOG(LogApexDrive, Warning, TEXT("PossessVehicle called with null vehicle."));
		return;
	}

	// Single entry point for vehicle possession; no vehicle internals touched.
	Possess(Vehicle);
}

void AADPlayerController::ExitVehicle()
{
	if (AADVehicle* Vehicle = PossessedVehicle.Get())
	{
		UnPossess();
		UE_LOG(LogApexDrive, Log, TEXT("Player exited vehicle %s."), *Vehicle->GetName());
	}
}

AADVehicle* AADPlayerController::GetPossessedVehicle() const
{
	return PossessedVehicle.Get();
}

void AADPlayerController::HandleVehicleExitRequested()
{
	// The vehicle asked (E pressed). We own the decision to comply.
	ExitVehicle();
}
