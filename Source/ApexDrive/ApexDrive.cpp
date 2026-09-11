// ApexDrive.cpp - Primary game module implementation.
// Location: Source/ApexDrive/ApexDrive.cpp
#include "ApexDrive.h"
#include "Modules/ModuleManager.h"

/** Definitions of the logging categories declared in ApexDrive.h. */
DEFINE_LOG_CATEGORY(LogApexDrive);
DEFINE_LOG_CATEGORY(LogADTraffic);

/**
 * FApexDriveModule - the primary game module.
 *
 * Deliberately minimal: it only proves the module loads and that the logging
 * category works. Game logic never goes here; it goes into the classes under
 * Source/ApexDrive/Core/ and future system folders.
 */
class FApexDriveModule : public FDefaultGameModuleImpl
{
public:
	virtual void StartupModule() override
	{
		Super::StartupModule();

		// Example log message: visible in the Output Log when the project loads.
		UE_LOG(LogApexDrive, Log, TEXT("ApexDrive module started."));
	}

	virtual void ShutdownModule() override
	{
		UE_LOG(LogApexDrive, Log, TEXT("ApexDrive module shut down."));
		Super::ShutdownModule();
	}
};

// Registers ApexDrive as the primary game module (one per project).
IMPLEMENT_PRIMARY_GAME_MODULE(FApexDriveModule, ApexDrive, "ApexDrive");
