// ADProgressionConfigDataAsset.cpp - Implementation of UADProgressionConfigDataAsset.
// Location: Source/ApexDrive/Progression/ADProgressionConfigDataAsset.cpp
#include "Progression/ADProgressionConfigDataAsset.h"

FPrimaryAssetId UADProgressionConfigDataAsset::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(TEXT("ADProgression"), GetFName());
}

int32 UADProgressionConfigDataAsset::GetXPForLevel(int32 Level) const
{
	// Level 1 needs 0; XPForLevel[0] is the price of level 2, etc.
	if (Level <= 1 || XPForLevel.Num() == 0)
	{
		return 0;
	}
	const int32 Index = Level - 2;
	return Index < XPForLevel.Num() ? XPForLevel[Index] : -1;
}

bool UADProgressionConfigDataAsset::ValidateConfig(FString& OutError) const
{
	for (int32 i = 1; i < XPForLevel.Num(); ++i)
	{
		if (XPForLevel[i] <= XPForLevel[i - 1])
		{
			OutError = TEXT("XPForLevel must ascend (cumulative thresholds).");
			return false;
		}
		if (XPForLevel[i] < 0)
		{
			OutError = TEXT("XPForLevel must be non-negative.");
			return false;
		}
	}

	TSet<FName> UnlockIDs;
	for (const FADUnlockDef& Unlock : UnlockDefs)
	{
		if (Unlock.UnlockID.IsNone() || UnlockIDs.Contains(Unlock.UnlockID))
		{
			OutError = TEXT("UnlockDefs needs unique non-empty UnlockIDs.");
			return false;
		}
		UnlockIDs.Add(Unlock.UnlockID);
	}

	TSet<FName> VehicleIDs;
	for (const FADVehicleCatalogEntry& Entry : VehicleCatalog)
	{
		if (Entry.VehicleID.IsNone() || VehicleIDs.Contains(Entry.VehicleID))
		{
			OutError = TEXT("VehicleCatalog needs unique non-empty VehicleIDs.");
			return false;
		}
		VehicleIDs.Add(Entry.VehicleID);
		if (Entry.Price < 0 || !Entry.PawnClass)
		{
			OutError = FString::Printf(TEXT("Vehicle %s has a negative price or no pawn class."),
				*Entry.VehicleID.ToString());
			return false;
		}
	}
	if (!StarterVehicleID.IsNone() && !VehicleIDs.Contains(StarterVehicleID))
	{
		OutError = TEXT("StarterVehicleID does not match the catalog.");
		return false;
	}

	TSet<FName> UpgradeIDs;
	for (const FADUpgradeDef& Upgrade : UpgradeCatalog)
	{
		if (Upgrade.UpgradeID.IsNone() || UpgradeIDs.Contains(Upgrade.UpgradeID))
		{
			OutError = TEXT("UpgradeCatalog needs unique non-empty UpgradeIDs.");
			return false;
		}
		UpgradeIDs.Add(Upgrade.UpgradeID);
		if (Upgrade.Cost < 0)
		{
			OutError = FString::Printf(TEXT("Upgrade %s has a negative cost."), *Upgrade.UpgradeID.ToString());
			return false;
		}
	}

	for (const FADCustomizationPreset& Preset : Presets)
	{
		if (Preset.PresetID.IsNone())
		{
			OutError = TEXT("Presets need non-empty PresetIDs.");
			return false;
		}
		if (!WheelOptions.Contains(Preset.WheelOption) && !Preset.WheelOption.IsNone())
		{
			OutError = FString::Printf(TEXT("Preset %s references an unknown wheel option."),
				*Preset.PresetID.ToString());
			return false;
		}
		if (!BodyKitOptions.Contains(Preset.BodyKitOption) && !Preset.BodyKitOption.IsNone())
		{
			OutError = FString::Printf(TEXT("Preset %s references an unknown body-kit option."),
				*Preset.PresetID.ToString());
			return false;
		}
	}

	if (MaxOwnedVehicles <= 0 || DefaultGarageCapacity <= 0 || MaxMoney <= 0)
	{
		OutError = TEXT("MaxOwnedVehicles/DefaultGarageCapacity/MaxMoney must be positive.");
		return false;
	}
	OutError.Reset();
	return true;
}
