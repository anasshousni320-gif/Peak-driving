// ADProgressionManager.h - Central progression coordinator.
// Location: Source/ApexDrive/Progression/ADProgressionManager.h
//
// Owns the six subsystems (XP, economy, ownership, upgrades, customization,
// save) and coordinates cross-subsystem transactions (validate everything,
// then mutate, then save). Event-driven: no Tick. Pawn spawning/possession
// stays in Gameplay glue, which reads this manager and applies upgrades
// through the Core stat-modifier interface.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Progression/ADProgressionTypes.h"
#include "ADProgressionManager.generated.h"

class UADPlayerProgression;
class UADEconomy;
class UADVehicleOwnership;
class UADVehicleUpgrades;
class UADVehicleCustomization;
class UADProgressionConfigDataAsset;
class UADProgressionSaveGame;
class AADGarage;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FADVehicleStored, FName, GarageID, FGuid, InstanceID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FADVehicleRetrieved, FName, GarageID, FGuid, InstanceID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FADActiveVehicleChanged, FGuid, InstanceID);

/**
 * AADProgressionManager - one per level (persistent profile data survives via
 * the save slot, not via the actor). All mutations optionally auto-save.
 */
UCLASS()
class AADProgressionManager : public AActor
{
	GENERATED_BODY()

public:
	AADProgressionManager();

	/** Current payload version (bump only with a migration path). */
	static constexpr int32 ProgressionSaveVersion = 1;

	/** Save slot name (single profile this step). */
	static FString ProgressionSaveSlot() { return TEXT("ApexDriveProgression"); }

	//~ Configuration -------------------------------------------------------------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression")
	TObjectPtr<UADProgressionConfigDataAsset> ProgressionConfig = nullptr;

	/** Persist after every mutation (disable for batch setup, then save once). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ApexDrive|Progression")
	bool bAutoSave = true;

	//~ Subsystems (UI/debug read + bind here; they never drive each other) ------
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Progression")
	UADPlayerProgression* GetProgression() const { return PlayerProgression; }

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Progression")
	UADEconomy* GetEconomy() const { return Economy; }

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Progression")
	UADVehicleOwnership* GetOwnership() const { return Ownership; }

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Progression")
	UADVehicleUpgrades* GetUpgrades() const { return Upgrades; }

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Progression")
	UADVehicleCustomization* GetCustomization() const { return Customization; }

	//~ XP / missions ------------------------------------------------------------------
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Progression")
	int32 AddXP(int32 Amount, EADProgressionSource Source);

	/** Mission completion intake (unlocks + configured mission XP, once per mission). */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Progression")
	bool RecordMissionCompleted(FName MissionID);

	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Progression")
	bool GrantUnlock(FName UnlockID);

	//~ Economy ------------------------------------------------------------------------------
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Progression")
	EADTransactionResult EarnMoney(int32 Amount);

	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Progression")
	EADTransactionResult SpendMoney(int32 Amount);

	//~ Ownership -------------------------------------------------------------------------------
	/** Validated purchase (level/unlock/money/capacity); outputs the instance. */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Progression")
	bool PurchaseVehicle(FName VehicleID, FGuid& OutInstanceID, FString& OutError);

	/** Reward/grant path (no money moved). */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Progression")
	bool GrantVehicle(FName VehicleID, FGuid& OutInstanceID, FString& OutError);

	/** Sells with configured refund fraction; cleans upgrades/customization/garages. */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Progression")
	bool SellVehicle(FGuid InstanceID, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Progression")
	bool SelectActiveVehicle(FGuid InstanceID);

	//~ Upgrades ------------------------------------------------------------------------------------------------
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Progression")
	bool PurchaseUpgrade(FName UpgradeID, FGuid InstanceID, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Progression")
	bool RemoveUpgrade(FName UpgradeID, FGuid InstanceID);

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Progression")
	FADVehicleStatModifiers GetCombinedModifiers(FGuid InstanceID) const;

	/** Pawn class for a catalogue VehicleID (coordinator spawning). */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Progression")
	bool GetVehiclePawnClass(FName VehicleID, TSubclassOf<AActor>& OutClass) const;

	/** Pursuit-escape XP (police bridge). */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Progression")
	void GrantPoliceEscapeReward();

	/** Event-completion XP (event bridge). */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Progression")
	void GrantEventReward();

	//~ Customization (visual only) ------------------------------------------------------------------
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Progression")
	bool SetPaint(FGuid InstanceID, FLinearColor Color, bool bAllowFreeColor, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Progression")
	bool SetWheels(FGuid InstanceID, FName WheelOption, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Progression")
	bool SetBodyKit(FGuid InstanceID, FName BodyKitOption, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Progression")
	bool ApplyCustomizationPreset(FGuid InstanceID, FName PresetID, FString& OutError);

	//~ Garage (data ops; pawn movement in the coordinator) ----------------------------------
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Progression")
	bool StoreVehicleAtGarage(FName GarageID, FGuid InstanceID, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Progression")
	bool RetrieveVehicleFromGarage(FName GarageID, FGuid InstanceID, FString& OutError);

	//~ Save / load ------------------------------------------------------------------------------------------------
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Progression")
	bool SaveProgression();

	/** Loads the slot; missing/corrupt/future versions fall back to defaults. */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Progression")
	bool LoadProgression();

	UFUNCTION(BlueprintPure, Category = "ApexDrive|Progression")
	FADProgressionTelemetry GetTelemetry() const;

	/** Multi-line debug text (XP/level/money/vehicles/upgrades/garages/unlocks). */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Progression")
	FString GetDebugText() const;

	//~ Events -------------------------------------------------------------------------------------------------------
	UPROPERTY(BlueprintAssignable, Category = "ApexDrive|Progression")
	FADVehicleStored OnVehicleStored;

	UPROPERTY(BlueprintAssignable, Category = "ApexDrive|Progression")
	FADVehicleRetrieved OnVehicleRetrieved;

	UPROPERTY(BlueprintAssignable, Category = "ApexDrive|Progression")
	FADActiveVehicleChanged OnActiveVehicleChanged;

	/** Finds the level's manager (single instance expected). */
	static AADProgressionManager* Get(const UWorld* World);

	/** Drops records whose VehicleID is not in the live catalogue (load sanitize). */
	static TArray<FADOwnedVehicle> FilterOwnedVehicles(const TArray<FADOwnedVehicle>& Records,
		const TArray<FADVehicleCatalogEntry>& Catalog);

protected:
	virtual void BeginPlay() override;

private:
	/** Subsystem construction from config + starter grant (no save wipe). */
	void InitializeSubsystems();

	/** Catalogue lookup (null when unknown). */
	const FADVehicleCatalogEntry* FindVehicleEntry(FName VehicleID) const;

	/** Shared purchase/grant validation (no mutation). */
	bool ValidateAcquisition(const FADVehicleCatalogEntry& Entry, FString& OutError) const;

	void AutoSave();

	UPROPERTY()
	TObjectPtr<UADPlayerProgression> PlayerProgression = nullptr;

	UPROPERTY()
	TObjectPtr<UADEconomy> Economy = nullptr;

	UPROPERTY()
	TObjectPtr<UADVehicleOwnership> Ownership = nullptr;

	UPROPERTY()
	TObjectPtr<UADVehicleUpgrades> Upgrades = nullptr;

	UPROPERTY()
	TObjectPtr<UADVehicleCustomization> Customization = nullptr;
};
