// ADVehicleUpgrades.h - Catalogued performance upgrades per instance.
// Location: Source/ApexDrive/Progression/ADVehicleUpgrades.h
//
// Install/remove/replace with validation (slot order, prereqs, unlocks,
// player level) and combined-modifier computation (multiplicative stacking).
// Money moves in the manager; this class never touches the economy.
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Progression/ADProgressionTypes.h"
#include "ADVehicleUpgrades.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FADUpgradesChanged, FGuid, InstanceID);

/**
 * UADVehicleUpgrades - per-instance installed sets + catalogue validation.
 * Levels install strictly in slot order (L2 needs L1); replacing = installing
 * the next level. Combined modifiers feed IADStatModifiable via the manager.
 */
UCLASS()
class UADVehicleUpgrades : public UObject
{
	GENERATED_BODY()

public:
	void Initialize(const TArray<FADUpgradeDef>& InCatalog);

	/** Validates install (catalogue, order, prereq, unlock, level). Error text out. */
	bool CanInstall(FName UpgradeID, FGuid InstanceID, int32 PlayerLevel,
		const TSet<FName>& UnlockedIDs, FString& OutError) const;

	/** Installs (validated); replaces lower levels of the same slot. */
	bool InstallUpgrade(FName UpgradeID, FGuid InstanceID);

	/** Removes one installed upgrade; false when absent. */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Progression")
	bool RemoveUpgrade(FName UpgradeID, FGuid InstanceID);

	/** Removes every installed upgrade of an instance (sell path). */
	void RemoveAllForInstance(FGuid InstanceID);

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Progression")
	TArray<FName> GetInstalledUpgrades(FGuid InstanceID) const;

	/** Product of installed modifiers (stock when empty/unknown). */
	FADVehicleStatModifiers GetCombinedModifiers(FGuid InstanceID) const;

	/** Catalogue lookup (null when unknown). */
	const FADUpgradeDef* FindUpgrade(FName UpgradeID) const;

	//~ Save support ----------------------------------------------------------------------
	TArray<FADInstalledUpgradeRecord> BuildSaveRecords() const;
	void LoadRecords(const TArray<FADInstalledUpgradeRecord>& Records);

	UPROPERTY(BlueprintAssignable, Category = "ApexDrive|Progression")
	FADUpgradesChanged OnUpgradesChanged;

private:
	/** Highest installed level in a slot for an instance (0 = none). */
	int32 GetSlotLevel(FGuid InstanceID, EADUpgradeSlot Slot) const;

	TArray<FADUpgradeDef> Catalog;

	/** Runtime installed sets (save shape mirrored in BuildSaveRecords). */
	TMap<FGuid, TArray<FName>> Installed;
};
