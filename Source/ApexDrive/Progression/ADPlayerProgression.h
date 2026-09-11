// ADPlayerProgression.h - XP, levels and unlocks.
// Location: Source/ApexDrive/Progression/ADPlayerProgression.h
//
// Pure progression state: XP total, level derived from the config curve,
// unlock set evaluated against level + completed missions. No money, no
// vehicles, no UI. World-free and automation-testable.
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Progression/ADProgressionTypes.h"
#include "ADPlayerProgression.generated.h"

class UADProgressionConfigDataAsset;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FADXPChanged, int32, TotalXP, int32, PlayerLevel);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FADLevelUp, int32, NewLevel);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FADUnlocked, FName, UnlockID);

/**
 * UADPlayerProgression - XP/level/unlock state machine.
 * Levels derive from cumulative thresholds (config XPForLevel); multiple
 * level-ups from one grant are all broadcast in order.
 */
UCLASS()
class UADPlayerProgression : public UObject
{
	GENERATED_BODY()

public:
	/** Loads curve + unlock defs (copies; asset never written). */
	void Initialize(const UADProgressionConfigDataAsset* Config);

	/** Adds XP; returns levels gained (0+). Source is telemetry only. */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Progression")
	int32 AddXP(int32 Amount, EADProgressionSource Source);

	/** Records a completed mission (mission-gated unlocks); true when first recorded. */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Progression")
	bool RecordMissionCompleted(FName MissionID);

	/** Grants an unlock directly (mission rewards, debug); false when unknown/owned. */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Progression")
	bool GrantUnlock(FName UnlockID);

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Progression")
	int32 GetXP() const { return TotalXP; }

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Progression")
	int32 GetPlayerLevel() const { return PlayerLevel; }

	/** XP for the next level (-1 = max). */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Progression")
	int32 GetXPForNextLevel() const;

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Progression")
	bool HasUnlock(FName UnlockID) const { return UnlockedIDs.Contains(UnlockID); }

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Progression")
	TArray<FName> GetUnlockedIDs() const;

	//~ Save support ----------------------------------------------------------------------
	int32 GetTotalXP() const { return TotalXP; }
	void LoadState(int32 SavedXP, const TArray<FName>& SavedUnlocks);

	UPROPERTY(BlueprintAssignable, Category = "ApexDrive|Progression")
	FADXPChanged OnXPChanged;

	UPROPERTY(BlueprintAssignable, Category = "ApexDrive|Progression")
	FADLevelUp OnLevelUp;

	UPROPERTY(BlueprintAssignable, Category = "ApexDrive|Progression")
	FADUnlocked OnUnlocked;

private:
	/** Level for an XP total under the loaded curve. */
	int32 ComputeLevel(int32 XP) const;

	/** Unlocks newly satisfied unlocks; broadcasts each. */
	void EvaluateUnlocks();

	TArray<int32> XPCurve;
	TArray<FADUnlockDef> UnlockDefs;

	int32 TotalXP = 0;
	int32 PlayerLevel = 1;

	UPROPERTY()
	TSet<FName> UnlockedIDs;

	UPROPERTY()
	TSet<FName> CompletedMissions;
};
