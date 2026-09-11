// ADProgressionSaveGame.h - Versioned progression save object.
// Location: Source/ApexDrive/Progression/ADProgressionSaveGame.h
//
// USaveGame serializable snapshot: XP, money, unlocks, ownership, upgrades,
// customization, garages. Versioned + migration-ready: loaders reject newer
// versions and sanitize unknown IDs against the live catalogue.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Progression/ADProgressionTypes.h"
#include "ADProgressionSaveGame.generated.h"

/**
 * UADProgressionSaveGame - slot payload. Plain data; the manager fills and
 * consumes it. Bump SaveVersion only with a migration path in the manager.
 */
UCLASS()
class UADProgressionSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	/** Payload version this object was written with. */
	UPROPERTY()
	int32 SaveVersion = 0;

	UPROPERTY()
	int32 TotalXP = 0;

	UPROPERTY()
	int32 Money = 0;

	UPROPERTY()
	TArray<FName> UnlockedIDs;

	UPROPERTY()
	TArray<FADOwnedVehicle> OwnedVehicles;

	UPROPERTY()
	FGuid ActiveInstanceID;

	UPROPERTY()
	TArray<FADInstalledUpgradeRecord> InstalledUpgrades;

	UPROPERTY()
	TArray<FADVehicleCustomization> Customizations;

	UPROPERTY()
	TArray<FADGarageSaveRecord> Garages;

	UPROPERTY()
	TArray<FName> CompletedMissions;
};
