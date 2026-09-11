// ADPoliceConfigDataAsset.cpp - Implementation of UADPoliceConfigDataAsset.
// Location: Source/ApexDrive/Police/ADPoliceConfigDataAsset.cpp
#include "Police/ADPoliceConfigDataAsset.h"

FPrimaryAssetId UADPoliceConfigDataAsset::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(TEXT("ADPolice"), GetFName());
}

bool UADPoliceConfigDataAsset::ValidateConfig(FString& OutError) const
{
	if (LoseSightRadiusCM < SightRadiusCM)
	{
		OutError = TEXT("LoseSightRadiusCM must be >= SightRadiusCM (hysteresis).");
		return false;
	}
	float LastRequired = -1.0f;
	for (const FADWantedLevelDef& LevelDef : WantedLevels)
	{
		if (LevelDef.Level <= 0 || LevelDef.HeatRequired < 0.0f || LevelDef.HeatRequired > 100.0f)
		{
			OutError = TEXT("Wanted level has an out-of-range Level/HeatRequired.");
			return false;
		}
		if (LevelDef.HeatRequired <= LastRequired)
		{
			OutError = TEXT("WantedLevels must ascend by HeatRequired.");
			return false;
		}
		LastRequired = LevelDef.HeatRequired;
		if (LevelDef.MaxPursuers <= 0 || LevelDef.SearchDurationSeconds <= 0.0f || LevelDef.HeatDecayPerSecond <= 0.0f)
		{
			OutError = TEXT("Wanted level has a non-positive pursuer/search/decay value.");
			return false;
		}
	}
	TSet<FName> SeenIDs;
	for (const FADEventDef& EventDef : EventDefs)
	{
		if (EventDef.EventID.IsNone())
		{
			OutError = TEXT("Event def has an empty EventID.");
			return false;
		}
		if (SeenIDs.Contains(EventDef.EventID))
		{
			OutError = FString::Printf(TEXT("Duplicate EventID %s."), *EventDef.EventID.ToString());
			return false;
		}
		SeenIDs.Add(EventDef.EventID);
	}
	if (MaxActivePolice < PatrolCount)
	{
		OutError = TEXT("MaxActivePolice must be >= PatrolCount.");
		return false;
	}
	OutError.Reset();
	return true;
}

void UADPoliceConfigDataAsset::EnsureDefaultContent()
{
	if (WantedLevels.Num() == 0)
	{
		FADWantedLevelDef L1; L1.Level = 1; L1.HeatRequired = 25.0f; L1.MaxPursuers = 1; L1.SearchDurationSeconds = 20.0f; L1.HeatDecayPerSecond = 2.0f;
		FADWantedLevelDef L2; L2.Level = 2; L2.HeatRequired = 50.0f; L2.MaxPursuers = 2; L2.SearchDurationSeconds = 30.0f; L2.HeatDecayPerSecond = 1.5f;
		FADWantedLevelDef L3; L3.Level = 3; L3.HeatRequired = 75.0f; L3.MaxPursuers = 3; L3.SearchDurationSeconds = 45.0f; L3.HeatDecayPerSecond = 1.0f;
		WantedLevels = { L1, L2, L3 };
	}
	if (EventDefs.Num() == 0)
	{
		FADEventDef Roadblock; Roadblock.EventID = TEXT("EVENT_ROADBLOCK_01"); Roadblock.Type = EADDynamicEventType::Roadblock;
		Roadblock.RadiusCM = 1500.0f; Roadblock.DurationSeconds = 120.0f; Roadblock.bBlocksRoad = true; Roadblock.BlockerCount = 2;
		FADEventDef Accident; Accident.EventID = TEXT("EVENT_ACCIDENT_01"); Accident.Type = EADDynamicEventType::Accident;
		Accident.RadiusCM = 800.0f; Accident.DurationSeconds = 90.0f; Accident.bBlocksRoad = true; Accident.BlockerCount = 1;
		FADEventDef Emergency; Emergency.EventID = TEXT("EVENT_EMERGENCY_01"); Emergency.Type = EADDynamicEventType::EmergencyResponse;
		Emergency.RadiusCM = 500.0f; Emergency.DurationSeconds = 60.0f; Emergency.bBlocksRoad = false; Emergency.BlockerCount = 0;
		EventDefs = { Roadblock, Accident, Emergency };
	}
}
