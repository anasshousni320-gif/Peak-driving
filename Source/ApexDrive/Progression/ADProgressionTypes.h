// ADProgressionTypes.h - Shared progression value types.
// Location: Source/ApexDrive/Progression/ADProgressionTypes.h
//
// Pure data + tiny helpers; CoreMinimal + Core modifiers only. Never includes
// Vehicles/, Traffic/, Missions/, Police/ or UI/ headers.
#pragma once

#include "CoreMinimal.h"
#include "Core/ADVehicleModifiers.h"
#include "ADProgressionTypes.generated.h"

/** Performance/visual upgrade slots. Stats (accel/top-speed/grip/steering) arrive via modifiers. */
UENUM(BlueprintType)
enum class EADUpgradeSlot : uint8
{
	Engine,
	Transmission,
	Brakes,
	Suspension,
	Tires
};

/** Unlock categories (what an UnlockID gates). */
UENUM(BlueprintType)
enum class EADUnlockType : uint8
{
	Vehicle,
	Upgrade,
	Garage,
	Feature
};

/** Money transaction outcome (validation is explicit, never silent). */
UENUM(BlueprintType)
enum class EADTransactionResult : uint8
{
	Success,
	InvalidAmount,
	InsufficientFunds,
	LimitReached
};

/** Where XP came from (telemetry + future balancing). */
UENUM(BlueprintType)
enum class EADProgressionSource : uint8
{
	Mission,
	Event,
	PoliceEscape,
	Debug
};

/** One unlock entry (data; evaluation lives in UADPlayerProgression). */
USTRUCT(BlueprintType)
struct FADUnlockDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression")
	FName UnlockID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression")
	EADUnlockType UnlockType = EADUnlockType::Feature;

	/** Player level required (<= 1 = no level gate). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression", meta = (ClampMin = "1"))
	int32 RequiredLevel = 1;

	/** Stable mission ID required (None = no mission gate). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression")
	FName RequiredMissionID = NAME_None;
};

/** One purchasable upgrade level (data; validation in UADVehicleUpgrades). */
USTRUCT(BlueprintType)
struct FADUpgradeDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression")
	FName UpgradeID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression")
	EADUpgradeSlot Slot = EADUpgradeSlot::Engine;

	/** 1-based step within the slot (levels install in order). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression", meta = (ClampMin = "1"))
	int32 Level = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression", meta = (ClampMin = "0"))
	int32 Cost = 500;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression", meta = (ClampMin = "1"))
	int32 RequiredPlayerLevel = 1;

	/** Previous-level UpgradeID required (None = first in slot). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression")
	FName RequiredUpgradeID = NAME_None;

	/** Unlock gate (None = none). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression")
	FName RequiredUnlockID = NAME_None;

	/** Multiplicative effect (1.0 = stock on every axis). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression")
	FADVehicleStatModifiers Modifiers;
};

/** One buyable vehicle (data; spawning stays in Gameplay glue). */
USTRUCT(BlueprintType)
struct FADVehicleCatalogEntry
{
	GENERATED_BODY()

	/** Stable vehicle ID (save-compatible, never renamed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression")
	FName VehicleID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression", meta = (ClampMin = "0"))
	int32 Price = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression", meta = (ClampMin = "1"))
	int32 RequiredPlayerLevel = 1;

	/** Unlock gate (None = none). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression")
	FName RequiredUnlockID = NAME_None;

	/** Pawn class to spawn (BP child of AADVehicle). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression")
	TSubclassOf<AActor> PawnClass = nullptr;
};

/** One owned vehicle instance (stable FGuid identity across saves). */
USTRUCT(BlueprintType)
struct FADOwnedVehicle
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Progression")
	FGuid InstanceID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Progression")
	FName VehicleID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Progression")
	FText CustomName;

	bool IsValidRecord() const { return InstanceID.IsValid() && !VehicleID.IsNone(); }
};

/** Installed-upgrade record for one vehicle instance (save shape). */
USTRUCT(BlueprintType)
struct FADInstalledUpgradeRecord
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Progression")
	FGuid InstanceID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Progression")
	TArray<FName> UpgradeIDs;
};

/** Visual customization of one vehicle instance (performance lives in upgrades). */
USTRUCT(BlueprintType)
struct FADVehicleCustomization
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Progression")
	FGuid InstanceID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Progression")
	FLinearColor PaintColor = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Progression")
	FName WheelOption = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Progression")
	FName BodyKitOption = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Progression")
	FName PresetID = NAME_None;
};

/** Named visual preset (data; no performance content by construction). */
USTRUCT(BlueprintType)
struct FADCustomizationPreset
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression")
	FName PresetID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression")
	FLinearColor PaintColor = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression")
	FName WheelOption = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression")
	FName BodyKitOption = NAME_None;
};

/** Garage contents record (save shape; live lists live on garage actors). */
USTRUCT(BlueprintType)
struct FADGarageSaveRecord
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Progression")
	FName GarageID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ApexDrive|Progression")
	TArray<FGuid> StoredInstanceIDs;
};

/** UI/debug-facing progression snapshot (no logic, no refs). */
USTRUCT(BlueprintType)
struct FADProgressionTelemetry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Progression")
	int32 PlayerLevel = 1;

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Progression")
	int32 XP = 0;

	/** XP needed for the next level (-1 = max level). */
	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Progression")
	int32 XPForNextLevel = -1;

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Progression")
	int32 Money = 0;

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Progression")
	int32 OwnedVehicles = 0;

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Progression")
	FName ActiveVehicleID = NAME_None;

	UPROPERTY(BlueprintReadOnly, Category = "ApexDrive|Progression")
	int32 UnlockCount = 0;
};
