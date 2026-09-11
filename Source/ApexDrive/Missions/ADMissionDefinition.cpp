// ADMissionDefinition.cpp - Implementation of UADMissionDefinition.
// Location: Source/ApexDrive/Missions/ADMissionDefinition.cpp
#include "Missions/ADMissionDefinition.h"

#include "ApexDrive.h" // LogApexDrive
#include "AssetManager/AssetManager.h"

FPrimaryAssetId UADMissionDefinition::GetPrimaryAssetId() const
{
	// PrimaryAssetType "ADMission" + asset name; MissionID (FName) is the
	// gameplay-level stable id used by the manager and the future save system.
	return FPrimaryAssetId(TEXT("ADMission"), GetFName());
}

bool UADMissionDefinition::ValidateDefinition(FString& OutError) const
{
	if (MissionID.IsNone())
	{
		OutError = TEXT("MissionID is empty.");
		return false;
	}

	if (Objectives.Num() == 0)
	{
		OutError = FString::Printf(TEXT("Mission %s has no objectives."), *MissionID.ToString());
		return false;
	}

	TSet<FName> SeenIDs;
	for (const FADMissionObjectiveDef& Objective : Objectives)
	{
		if (Objective.ObjectiveID.IsNone())
		{
			OutError = FString::Printf(TEXT("Mission %s has an objective with an empty ObjectiveID."), *MissionID.ToString());
			return false;
		}
		if (SeenIDs.Contains(Objective.ObjectiveID))
		{
			OutError = FString::Printf(TEXT("Mission %s has a duplicate ObjectiveID %s."),
				*MissionID.ToString(), *Objective.ObjectiveID.ToString());
			return false;
		}
		SeenIDs.Add(Objective.ObjectiveID);

		if (Objective.RadiusCM < 0.0f || Objective.DurationSeconds < 0.0f || Objective.HoldTimeSeconds < 0.0f)
		{
			OutError = FString::Printf(TEXT("Mission %s objective %s has a negative radius/duration."),
				*MissionID.ToString(), *Objective.ObjectiveID.ToString());
			return false;
		}
	}

	if (TimeLimitSeconds < 0.0f)
	{
		OutError = FString::Printf(TEXT("Mission %s has a negative TimeLimitSeconds."), *MissionID.ToString());
		return false;
	}

	OutError.Reset();
	return true;
}
