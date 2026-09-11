// ADVehicleUpgrades.cpp - Implementation of UADVehicleUpgrades.
// Location: Source/ApexDrive/Progression/ADVehicleUpgrades.cpp
#include "Progression/ADVehicleUpgrades.h"

#include "ApexDrive.h" // LogApexDrive

void UADVehicleUpgrades::Initialize(const TArray<FADUpgradeDef>& InCatalog)
{
	Catalog = InCatalog;
	Installed.Reset();
}

bool UADVehicleUpgrades::CanInstall(FName UpgradeID, FGuid InstanceID, int32 PlayerLevel,
	const TSet<FName>& UnlockedIDs, FString& OutError) const
{
	if (!InstanceID.IsValid())
	{
		OutError = TEXT("Unknown vehicle instance.");
		return false;
	}
	const FADUpgradeDef* Def = FindUpgrade(UpgradeID);
	if (!Def)
	{
		OutError = FString::Printf(TEXT("Unknown upgrade %s."), *UpgradeID.ToString());
		return false;
	}
	const TArray<FName>* Owned = Installed.Find(InstanceID);
	if (Owned && Owned->Contains(UpgradeID))
	{
		OutError = TEXT("Upgrade already installed.");
		return false;
	}
	// Strict slot order: Level N needs Level N-1 of the same slot installed.
	if (Def->Level > 1)
	{
		bool bHasPrevious = false;
		if (Owned)
		{
			for (FName OwnedID : *Owned)
			{
				if (const FADUpgradeDef* OwnedDef = FindUpgrade(OwnedID))
				{
					if (OwnedDef->Slot == Def->Slot && OwnedDef->Level == Def->Level - 1)
					{
						bHasPrevious = true;
						break;
					}
				}
			}
		}
		if (!bHasPrevious)
		{
			OutError = TEXT("Requires the previous level in this slot.");
			return false;
		}
	}
	if (!Def->RequiredUpgradeID.IsNone() && (!Owned || !Owned->Contains(Def->RequiredUpgradeID)))
	{
		OutError = TEXT("Requires a prerequisite upgrade.");
		return false;
	}
	if (!Def->RequiredUnlockID.IsNone() && !UnlockedIDs.Contains(Def->RequiredUnlockID))
	{
		OutError = TEXT("Requires an unlock.");
		return false;
	}
	if (PlayerLevel < Def->RequiredPlayerLevel)
	{
		OutError = FString::Printf(TEXT("Requires player level %d."), Def->RequiredPlayerLevel);
		return false;
	}
	OutError.Reset();
	return true;
}

bool UADVehicleUpgrades::InstallUpgrade(FName UpgradeID, FGuid InstanceID)
{
	const FADUpgradeDef* Def = FindUpgrade(UpgradeID);
	if (!Def || !InstanceID.IsValid())
	{
		return false;
	}
	TArray<FName>& Owned = Installed.FindOrAdd(InstanceID);
	if (Owned.Contains(UpgradeID))
	{
		return false;
	}
	// Replace lower levels of the same slot (one level per slot stays live).
	for (int32 i = Owned.Num() - 1; i >= 0; --i)
	{
		if (const FADUpgradeDef* OwnedDef = FindUpgrade(Owned[i]))
		{
			if (OwnedDef->Slot == Def->Slot && OwnedDef->Level < Def->Level)
			{
				Owned.RemoveAt(i);
			}
		}
	}
	Owned.Add(UpgradeID);
	OnUpgradesChanged.Broadcast(InstanceID);
	UE_LOG(LogApexDrive, Log, TEXT("Upgrade installed: %s on %s."), *UpgradeID.ToString(), *InstanceID.ToString());
	return true;
}

bool UADVehicleUpgrades::RemoveUpgrade(FName UpgradeID, FGuid InstanceID)
{
	if (TArray<FName>* Owned = Installed.Find(InstanceID))
	{
		if (Owned->Remove(UpgradeID) > 0)
		{
			OnUpgradesChanged.Broadcast(InstanceID);
			return true;
		}
	}
	return false;
}

void UADVehicleUpgrades::RemoveAllForInstance(FGuid InstanceID)
{
	if (Installed.Remove(InstanceID) > 0)
	{
		OnUpgradesChanged.Broadcast(InstanceID);
	}
}

TArray<FName> UADVehicleUpgrades::GetInstalledUpgrades(FGuid InstanceID) const
{
	if (const TArray<FName>* Owned = Installed.Find(InstanceID))
	{
		return *Owned;
	}
	return TArray<FName>();
}

FADVehicleStatModifiers UADVehicleUpgrades::GetCombinedModifiers(FGuid InstanceID) const
{
	FADVehicleStatModifiers Combined;
	if (const TArray<FName>* Owned = Installed.Find(InstanceID))
	{
		for (FName UpgradeID : *Owned)
		{
			if (const FADUpgradeDef* Def = FindUpgrade(UpgradeID))
			{
				Combined.CombineWith(Def->Modifiers);
			}
		}
	}
	return Combined;
}

const FADUpgradeDef* UADVehicleUpgrades::FindUpgrade(FName UpgradeID) const
{
	for (const FADUpgradeDef& Def : Catalog)
	{
		if (Def.UpgradeID == UpgradeID)
		{
			return &Def;
		}
	}
	return nullptr;
}

TArray<FADInstalledUpgradeRecord> UADVehicleUpgrades::BuildSaveRecords() const
{
	TArray<FADInstalledUpgradeRecord> Records;
	for (const TPair<FGuid, TArray<FName>>& Pair : Installed)
	{
		if (Pair.Key.IsValid() && Pair.Value.Num() > 0)
		{
			FADInstalledUpgradeRecord Record;
			Record.InstanceID = Pair.Key;
			Record.UpgradeIDs = Pair.Value;
			Records.Add(Record);
		}
	}
	return Records;
}

void UADVehicleUpgrades::LoadRecords(const TArray<FADInstalledUpgradeRecord>& Records)
{
	Installed.Reset();
	for (const FADInstalledUpgradeRecord& Record : Records)
	{
		if (!Record.InstanceID.IsValid())
		{
			continue;
		}
		TArray<FName> Valid;
		for (FName UpgradeID : Record.UpgradeIDs)
		{
			if (FindUpgrade(UpgradeID) && !Valid.Contains(UpgradeID))
			{
				Valid.Add(UpgradeID);
			}
		}
		if (Valid.Num() > 0)
		{
			Installed.Add(Record.InstanceID, Valid);
		}
	}
}

int32 UADVehicleUpgrades::GetSlotLevel(FGuid InstanceID, EADUpgradeSlot Slot) const
{
	int32 Best = 0;
	if (const TArray<FName>* Owned = Installed.Find(InstanceID))
	{
		for (FName UpgradeID : *Owned)
		{
			if (const FADUpgradeDef* Def = FindUpgrade(UpgradeID))
			{
				if (Def->Slot == Slot)
				{
					Best = FMath::Max(Best, Def->Level);
				}
			}
		}
	}
	return Best;
}
