// ADPlayerProgression.cpp - Implementation of UADPlayerProgression.
// Location: Source/ApexDrive/Progression/ADPlayerProgression.cpp
#include "Progression/ADPlayerProgression.h"

#include "ApexDrive.h" // LogApexDrive
#include "Progression/ADProgressionConfigDataAsset.h"

void UADPlayerProgression::Initialize(const UADProgressionConfigDataAsset* Config)
{
	XPCurve.Reset();
	UnlockDefs.Reset();
	if (Config)
	{
		XPCurve = Config->XPForLevel;
		UnlockDefs = Config->UnlockDefs;
	}
	TotalXP = 0;
	PlayerLevel = 1;
	UnlockedIDs.Reset();
	CompletedMissions.Reset();
	EvaluateUnlocks();
}

int32 UADPlayerProgression::AddXP(int32 Amount, EADProgressionSource /*Source*/)
{
	if (Amount <= 0)
	{
		return 0;
	}
	TotalXP += Amount;
	OnXPChanged.Broadcast(TotalXP, PlayerLevel);

	const int32 NewLevel = ComputeLevel(TotalXP);
	int32 Gained = 0;
	while (PlayerLevel < NewLevel)
	{
		++PlayerLevel;
		++Gained;
		OnLevelUp.Broadcast(PlayerLevel);
		UE_LOG(LogApexDrive, Log, TEXT("Player reached level %d (%d XP)."), PlayerLevel, TotalXP);
	}
	EvaluateUnlocks();
	return Gained;
}

bool UADPlayerProgression::RecordMissionCompleted(FName MissionID)
{
	if (MissionID.IsNone())
	{
		return false;
	}
	if (CompletedMissions.Contains(MissionID))
	{
		return false;
	}
	CompletedMissions.Add(MissionID);
	EvaluateUnlocks();
	return true;
}

bool UADPlayerProgression::GrantUnlock(FName UnlockID)
{
	if (UnlockID.IsNone() || UnlockedIDs.Contains(UnlockID))
	{
		return false;
	}
	bool bKnown = false;
	for (const FADUnlockDef& Def : UnlockDefs)
	{
		if (Def.UnlockID == UnlockID)
		{
			bKnown = true;
			break;
		}
	}
	if (!bKnown)
	{
		UE_LOG(LogApexDrive, Warning, TEXT("GrantUnlock %s rejected: unknown unlock."), *UnlockID.ToString());
		return false;
	}
	UnlockedIDs.Add(UnlockID);
	OnUnlocked.Broadcast(UnlockID);
	UE_LOG(LogApexDrive, Log, TEXT("Unlock granted: %s."), *UnlockID.ToString());
	return true;
}

int32 UADPlayerProgression::GetXPForNextLevel() const
{
	// XPForLevel[Level-1] is the price of Level+1 (index Level-1 = level Level+1).
	const int32 Index = PlayerLevel - 1;
	return XPCurve.IsValidIndex(Index) ? XPCurve[Index] : -1;
}

TArray<FName> UADPlayerProgression::GetUnlockedIDs() const
{
	TArray<FName> Out = UnlockedIDs.Array();
	Out.Sort([](const FName& A, const FName& B) { return A.LexicalLess(B); });
	return Out;
}

void UADPlayerProgression::LoadState(int32 SavedXP, const TArray<FName>& SavedUnlocks)
{
	TotalXP = FMath::Max(SavedXP, 0);
	PlayerLevel = ComputeLevel(TotalXP);
	UnlockedIDs.Reset();
	for (FName ID : SavedUnlocks)
	{
		if (!ID.IsNone())
		{
			UnlockedIDs.Add(ID);
		}
	}
	EvaluateUnlocks();
}

int32 UADPlayerProgression::ComputeLevel(int32 XP) const
{
	int32 Level = 1;
	for (int32 Threshold : XPCurve)
	{
		if (XP >= Threshold)
		{
			++Level;
		}
		else
		{
			break;
		}
	}
	return Level;
}

void UADPlayerProgression::EvaluateUnlocks()
{
	for (const FADUnlockDef& Def : UnlockDefs)
	{
		if (Def.UnlockID.IsNone() || UnlockedIDs.Contains(Def.UnlockID))
		{
			continue;
		}
		if (PlayerLevel < Def.RequiredLevel)
		{
			continue;
		}
		if (!Def.RequiredMissionID.IsNone() && !CompletedMissions.Contains(Def.RequiredMissionID))
		{
			continue;
		}
		UnlockedIDs.Add(Def.UnlockID);
		OnUnlocked.Broadcast(Def.UnlockID);
		UE_LOG(LogApexDrive, Log, TEXT("Unlock earned: %s."), *Def.UnlockID.ToString());
	}
}
