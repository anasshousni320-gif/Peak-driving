// ADGameMode.cpp - Implementation of AADGameMode.
// Location: Source/ApexDrive/Core/ADGameMode.cpp
#include "Core/ADGameMode.h"
#include "Core/ADPlayerController.h"

#include "ApexDrive.h" // LogApexDrive

AADGameMode::AADGameMode()
{
	DefaultControllerClass = AADPlayerController::StaticClass();

	// Players spawn as the engine default pawn (ADefaultPawn); vehicle
	// possession is a designer flow (e.g. the test map's Level Blueprint calls
	// AADPlayerController::PossessVehicle). Spectator start was removed now
	// that a possessable vehicle exists.
	bStartPlayersAsSpectators = false;
}

void AADGameMode::StartPlay()
{
	Super::StartPlay();

	// Visible proof the mode came up on the loaded map.
	UE_LOG(LogApexDrive, Log, TEXT("ApexDrive: game mode started (%s)."), *GetName());
}
