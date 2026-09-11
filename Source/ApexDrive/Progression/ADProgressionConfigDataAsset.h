// ADProgressionConfigDataAsset.h - Data-driven progression configuration.
// Location: Source/ApexDrive/Progression/ADProgressionConfigDataAsset.h
//
// One asset (DA_Progression_*) feeds XP, unlocks, catalogue, upgrades,
// customization options and mission-XP mapping. No gameplay constants in C++.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Progression/ADProgressionTypes.h"
#include "ADProgressionConfigDataAsset.generated.h"

// Layering: pawn classes referenced generically. No Vehicles/ includes here.

/**
 * UADProgressionConfigDataAsset - all Step 10 tuning in one data asset.
 * Config only; C++ consumes, never writes.
 */
UCLASS(BlueprintType)
class UADProgressionConfigDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	//~ XP & levels --------------------------------------------------------------------
	/** Cumulative XP thresholds: index 0 = XP for level 2, etc. Empty = level 1 forever. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression|XP")
	TArray<int32> XPForLevel;

	/** XP granted per completed mission (stable MissionID keys; missing = MissionFallbackXP). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression|XP")
	TMap<FName, int32> MissionXP;

	/** Fallback mission XP when the mission has no table entry. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression|XP", meta = (ClampMin = "0"))
	int32 MissionFallbackXP = 100;

	/** XP for surviving a pursuit to clear (police bridge). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression|XP", meta = (ClampMin = "0"))
	int32 PoliceEscapeXP = 50;

	/** XP for a completed dynamic event (event bridge). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression|XP", meta = (ClampMin = "0"))
	int32 EventCompleteXP = 25;

	//~ Economy --------------------------------------------------------------------------
	/** New-profile starting balance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression|Economy", meta = (ClampMin = "0"))
	int32 StartingMoney = 2000;

	/** Balance ceiling (anti-overflow cap). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression|Economy", meta = (ClampMin = "1"))
	int32 MaxMoney = 10000000;

	/** Sell refund as a fraction of catalogue price (0..1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression|Economy", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SellRefundFraction = 0.5f;

	//~ Unlocks ----------------------------------------------------------------------------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression|Unlocks")
	TArray<FADUnlockDef> UnlockDefs;

	//~ Vehicles ----------------------------------------------------------------------------
	/** Buyable vehicles (stable VehicleIDs). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression|Vehicles")
	TArray<FADVehicleCatalogEntry> VehicleCatalog;

	/** Granted on first init (must match a catalog VehicleID; empty = none). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression|Vehicles")
	FName StarterVehicleID = NAME_None;

	/** Ownership ceiling. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression|Vehicles", meta = (ClampMin = "1"))
	int32 MaxOwnedVehicles = 10;

	//~ Upgrades -----------------------------------------------------------------------------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression|Upgrades")
	TArray<FADUpgradeDef> UpgradeCatalog;

	//~ Customization (visual only; never performance) --------------------------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression|Customization")
	TArray<FLinearColor> PaintPalette;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression|Customization")
	TArray<FName> WheelOptions;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression|Customization")
	TArray<FName> BodyKitOptions;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression|Customization")
	TArray<FADCustomizationPreset> Presets;

	//~ Garage ---------------------------------------------------------------------------------
	/** Default capacity for garages without an override. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression|Garage", meta = (ClampMin = "1"))
	int32 DefaultGarageCapacity = 4;

	//~ Interface ----------------------------------------------------------------------------------
	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	/** Data validation (no world needed; used by automation tests). */
	bool ValidateConfig(FString& OutError) const;

	/** XP threshold for a 1-based level (-1 = beyond max). */
	int32 GetXPForLevel(int32 Level) const;
};
