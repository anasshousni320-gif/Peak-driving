// ApexDrive.h - Primary game module API and the project's logging category.
// Location: Source/ApexDrive/ApexDrive.h
//
// This header lives at Source/ApexDrive/ (module root) because UnrealBuildTool
// requires the module's primary header to be named after the module.
#pragma once

#include "CoreMinimal.h"

/**
 * Primary logging category for all ApexDrive gameplay code.
 * Usage: UE_LOG(LogApexDrive, Log, TEXT("..."));
 * Filter in the Output Log with "LogApexDrive".
 */
DECLARE_LOG_CATEGORY_EXTERN(LogApexDrive, Log, All);

/**
 * System-specific category for the traffic system (Step 6) - road graph,
 * spawning, despawning and traffic-controller state transitions.
 * Declared here (module header) per CodingStandards §6.
 */
DECLARE_LOG_CATEGORY_EXTERN(LogADTraffic, Log, All);
