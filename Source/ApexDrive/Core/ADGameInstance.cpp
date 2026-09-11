// ADGameInstance.cpp - Implementation of UADGameInstance.
// Location: Source/ApexDrive/Core/ADGameInstance.cpp
#include "Core/ADGameInstance.h"

#include "ApexDrive.h" // LogApexDrive

void UADGameInstance::Init()
{
	Super::Init();

	// Earliest project-owned hook in the running game: proves the instance
	// configured in DefaultEngine.ini actually loaded.
	UE_LOG(LogApexDrive, Log, TEXT("ApexDrive: game instance initialized."));
}

void UADGameInstance::Shutdown()
{
	UE_LOG(LogApexDrive, Log, TEXT("ApexDrive: game instance shutting down."));
	Super::Shutdown();
}
