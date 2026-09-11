// ADProgressionManager.cpp - Implementation of AADProgressionManager.
// Location: Source/ApexDrive/Progression/ADProgressionManager.cpp
#include "Progression/ADProgressionManager.h"

#include "ApexDrive.h" // LogApexDrive
#include "Progression/ADProgressionConfigDataAsset.h"
#include "Progression/ADPlayerProgression.h"
#include "Progression/ADEconomy.h"
#include "Progression/ADVehicleOwnership.h"
#include "Progression/ADVehicleUpgrades.h"
#include "Progression/ADVehicleCustomization.h"
#include "Progression/ADProgressionSaveGame.h"
#include "Progression/ADGarage.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"

AADProgressionManager::AADProgressionManager()
{
	PrimaryActorTick.bCanEverTick = false;
}

AADProgressionManager* AADProgressionManager::Get(const UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}
	return Cast<AADProgressionManager>(UGameplayStatics::GetActorOfClass(World, AADProgressionManager::StaticClass()));
}

void AADProgressionManager::BeginPlay()
{
	Super::BeginPlay();

	if (ProgressionConfig)
	{
		FString ConfigError;
		if (!ProgressionConfig->ValidateConfig(ConfigError))
		{
			UE_LOG(LogApexDrive, Warning, TEXT("Progression config invalid: %s"), *ConfigError);
		}
	}
	else
	{
		UE_LOG(LogApexDrive, Warning, TEXT("Progression manager %s has no config; defaults apply."), *GetName());
	}

	InitializeSubsystems();

	// Existing profile wins; fresh profiles get the starter vehicle (validated
	// against the live catalogue, never granted blind).
	if (!LoadProgression() && ProgressionConfig && !ProgressionConfig->StarterVehicleID.IsNone()
		&& FindVehicleEntry(ProgressionConfig->StarterVehicleID) && Ownership && !Ownership->IsAtCapacity())
	{
		Ownership->AcquireVehicle(ProgressionConfig->StarterVehicleID);
	}
	UE_LOG(LogApexDrive, Log, TEXT("Progression manager ready."));
}

int32 AADProgressionManager::AddXP(int32 Amount, EADProgressionSource Source)
{
	if (!PlayerProgression)
	{
		return 0;
	}
	const int32 Gained = PlayerProgression->AddXP(Amount, Source);
	if (Amount > 0)
	{
		AutoSave();
	}
	return Gained;
}

bool AADProgressionManager::RecordMissionCompleted(FName MissionID)
{
	if (!PlayerProgression || MissionID.IsNone())
	{
		return false;
	}
	// Idempotent: the state and reward delegates both fire per completion.
	if (!PlayerProgression->RecordMissionCompleted(MissionID))
	{
		return false;
	}
	if (ProgressionConfig)
	{
		const int32* Mapped = ProgressionConfig->MissionXP.Find(MissionID);
		AddXP(Mapped ? *Mapped : ProgressionConfig->MissionFallbackXP, EADProgressionSource::Mission);
	}
	return true;
}

bool AADProgressionManager::GrantUnlock(FName UnlockID)
{
	if (!PlayerProgression)
	{
		return false;
	}
	const bool bGranted = PlayerProgression->GrantUnlock(UnlockID);
	if (bGranted)
	{
		AutoSave();
	}
	return bGranted;
}

EADTransactionResult AADProgressionManager::EarnMoney(int32 Amount)
{
	if (!Economy)
	{
		return EADTransactionResult::InvalidAmount;
	}
	const EADTransactionResult Result = Economy->Earn(Amount);
	if (Result == EADTransactionResult::Success || Result == EADTransactionResult::LimitReached)
	{
		AutoSave();
	}
	return Result;
}

EADTransactionResult AADProgressionManager::SpendMoney(int32 Amount)
{
	if (!Economy)
	{
		return EADTransactionResult::InvalidAmount;
	}
	const EADTransactionResult Result = Economy->Spend(Amount);
	if (Result == EADTransactionResult::Success)
	{
		AutoSave();
	}
	return Result;
}

bool AADProgressionManager::PurchaseVehicle(FName VehicleID, FGuid& OutInstanceID, FString& OutError)
{
	OutInstanceID.Invalidate();
	const FADVehicleCatalogEntry* Entry = FindVehicleEntry(VehicleID);
	if (!Entry)
	{
		OutError = FString::Printf(TEXT("Unknown vehicle %s."), *VehicleID.ToString());
		return false;
	}
	if (!ValidateAcquisition(*Entry, OutError))
	{
		return false;
	}
	if (!Economy || Economy->Spend(Entry->Price) != EADTransactionResult::Success)
	{
		OutError = TEXT("Insufficient funds.");
		return false;
	}
	OutInstanceID = Ownership->AcquireVehicle(VehicleID);
	if (!OutInstanceID.IsValid())
	{
		// Refund: ownership rejected after payment (capacity race).
		Economy->Earn(Entry->Price);
		OutError = TEXT("Garage ownership is full.");
		return false;
	}
	OutError.Reset();
	AutoSave();
	return true;
}

bool AADProgressionManager::GrantVehicle(FName VehicleID, FGuid& OutInstanceID, FString& OutError)
{
	OutInstanceID.Invalidate();
	const FADVehicleCatalogEntry* Entry = FindVehicleEntry(VehicleID);
	if (!Entry)
	{
		OutError = FString::Printf(TEXT("Unknown vehicle %s."), *VehicleID.ToString());
		return false;
	}
	if (!Ownership || Ownership->IsAtCapacity())
	{
		OutError = TEXT("Garage ownership is full.");
		return false;
	}
	OutInstanceID = Ownership->AcquireVehicle(VehicleID);
	if (!OutInstanceID.IsValid())
	{
		OutError = TEXT("Grant failed.");
		return false;
	}
	OutError.Reset();
	AutoSave();
	return true;
}

bool AADProgressionManager::SellVehicle(FGuid InstanceID, FString& OutError)
{
	FADOwnedVehicle Record;
	if (!Ownership || !Ownership->GetOwnedVehicle(InstanceID, Record))
	{
		OutError = TEXT("Unknown vehicle instance.");
		return false;
	}
	int32 Refund = 0;
	if (const FADVehicleCatalogEntry* Entry = FindVehicleEntry(Record.VehicleID))
	{
		Refund = FMath::RoundToInt(Entry->Price * (ProgressionConfig ? ProgressionConfig->SellRefundFraction : 0.5f));
	}
	// Evict from every garage roster holding it (rare scan, sell-time only).
	TArray<AActor*> GarageActors;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), AADGarage::StaticClass(), GarageActors);
	for (AActor* GarageActor : GarageActors)
	{
		if (AADGarage* Garage = Cast<AADGarage>(GarageActor))
		{
			Garage->RetrieveVehicle(InstanceID);
		}
	}
	if (Upgrades)
	{
		Upgrades->RemoveAllForInstance(InstanceID);
	}
	if (Customization)
	{
		Customization->RemoveForInstance(InstanceID);
	}
	if (!Ownership->RemoveVehicle(InstanceID))
	{
		OutError = TEXT("Sell failed.");
		return false;
	}
	if (Refund > 0 && Economy)
	{
		Economy->Earn(Refund);
	}
	OutError.Reset();
	AutoSave();
	return true;
}

bool AADProgressionManager::SelectActiveVehicle(FGuid InstanceID)
{
	if (!Ownership || !Ownership->SetActiveVehicle(InstanceID))
	{
		return false;
	}
	OnActiveVehicleChanged.Broadcast(InstanceID);
	AutoSave();
	return true;
}

bool AADProgressionManager::PurchaseUpgrade(FName UpgradeID, FGuid InstanceID, FString& OutError)
{
	FADOwnedVehicle Record;
	if (!Ownership || !Ownership->GetOwnedVehicle(InstanceID, Record))
	{
		OutError = TEXT("Unknown vehicle instance.");
		return false;
	}
	const FADUpgradeDef* Def = Upgrades ? Upgrades->FindUpgrade(UpgradeID) : nullptr;
	if (!Def)
	{
		OutError = FString::Printf(TEXT("Unknown upgrade %s."), *UpgradeID.ToString());
		return false;
	}
	TSet<FName> Unlocked;
	if (PlayerProgression)
	{
		for (FName ID : PlayerProgression->GetUnlockedIDs())
		{
			Unlocked.Add(ID);
		}
	}
	const int32 Level = PlayerProgression ? PlayerProgression->GetPlayerLevel() : 1;
	if (!Upgrades->CanInstall(UpgradeID, InstanceID, Level, Unlocked, OutError))
	{
		return false;
	}
	if (!Economy || Economy->Spend(Def->Cost) != EADTransactionResult::Success)
	{
		OutError = TEXT("Insufficient funds.");
		return false;
	}
	if (!Upgrades->InstallUpgrade(UpgradeID, InstanceID))
	{
		Economy->Earn(Def->Cost); // Refund on install race.
		OutError = TEXT("Install failed.");
		return false;
	}
	OutError.Reset();
	AutoSave();
	return true;
}

bool AADProgressionManager::RemoveUpgrade(FName UpgradeID, FGuid InstanceID)
{
	if (!Upgrades || !Upgrades->RemoveUpgrade(UpgradeID, InstanceID))
	{
		return false;
	}
	AutoSave();
	return true;
}

FADVehicleStatModifiers AADProgressionManager::GetCombinedModifiers(FGuid InstanceID) const
{
	return Upgrades ? Upgrades->GetCombinedModifiers(InstanceID) : FADVehicleStatModifiers();
}

bool AADProgressionManager::GetVehiclePawnClass(FName VehicleID, TSubclassOf<AActor>& OutClass) const
{
	const FADVehicleCatalogEntry* Entry = FindVehicleEntry(VehicleID);
	if (!Entry || !Entry->PawnClass)
	{
		return false;
	}
	OutClass = Entry->PawnClass;
	return true;
}

void AADProgressionManager::GrantPoliceEscapeReward()
{
	if (ProgressionConfig)
	{
		AddXP(ProgressionConfig->PoliceEscapeXP, EADProgressionSource::PoliceEscape);
	}
}

void AADProgressionManager::GrantEventReward()
{
	if (ProgressionConfig)
	{
		AddXP(ProgressionConfig->EventCompleteXP, EADProgressionSource::Event);
	}
}

bool AADProgressionManager::SetPaint(FGuid InstanceID, FLinearColor Color, bool bAllowFreeColor, FString& OutError)
{
	FADOwnedVehicle Record;
	if (!Ownership || !Ownership->GetOwnedVehicle(InstanceID, Record))
	{
		OutError = TEXT("Unknown vehicle instance.");
		return false;
	}
	if (!Customization || !Customization->SetPaint(InstanceID, Color, bAllowFreeColor, OutError))
	{
		return false;
	}
	AutoSave();
	return true;
}

bool AADProgressionManager::SetWheels(FGuid InstanceID, FName WheelOption, FString& OutError)
{
	FADOwnedVehicle Record;
	if (!Ownership || !Ownership->GetOwnedVehicle(InstanceID, Record))
	{
		OutError = TEXT("Unknown vehicle instance.");
		return false;
	}
	if (!Customization || !Customization->SetWheels(InstanceID, WheelOption, OutError))
	{
		return false;
	}
	AutoSave();
	return true;
}

bool AADProgressionManager::SetBodyKit(FGuid InstanceID, FName BodyKitOption, FString& OutError)
{
	FADOwnedVehicle Record;
	if (!Ownership || !Ownership->GetOwnedVehicle(InstanceID, Record))
	{
		OutError = TEXT("Unknown vehicle instance.");
		return false;
	}
	if (!Customization || !Customization->SetBodyKit(InstanceID, BodyKitOption, OutError))
	{
		return false;
	}
	AutoSave();
	return true;
}

bool AADProgressionManager::ApplyCustomizationPreset(FGuid InstanceID, FName PresetID, FString& OutError)
{
	FADOwnedVehicle Record;
	if (!Ownership || !Ownership->GetOwnedVehicle(InstanceID, Record))
	{
		OutError = TEXT("Unknown vehicle instance.");
		return false;
	}
	if (!Customization || !Customization->ApplyPreset(InstanceID, PresetID, OutError))
	{
		return false;
	}
	AutoSave();
	return true;
}

bool AADProgressionManager::StoreVehicleAtGarage(FName GarageID, FGuid InstanceID, FString& OutError)
{
	FADOwnedVehicle Record;
	if (!Ownership || !Ownership->GetOwnedVehicle(InstanceID, Record))
	{
		OutError = TEXT("Unknown vehicle instance.");
		return false;
	}
	AADGarage* Garage = AADGarage::FindGarage(GetWorld(), GarageID);
	if (!Garage)
	{
		OutError = FString::Printf(TEXT("Unknown garage %s."), *GarageID.ToString());
		return false;
	}
	if (!Garage->RequiredUnlockID.IsNone() && (!PlayerProgression || !PlayerProgression->HasUnlock(Garage->RequiredUnlockID)))
	{
		OutError = TEXT("Garage is locked.");
		return false;
	}
	const int32 DefaultCapacity = ProgressionConfig ? ProgressionConfig->DefaultGarageCapacity : 4;
	if (!Garage->StoreVehicle(InstanceID, DefaultCapacity))
	{
		OutError = TEXT("Garage is full.");
		return false;
	}
	OnVehicleStored.Broadcast(GarageID, InstanceID);
	OutError.Reset();
	AutoSave();
	return true;
}

bool AADProgressionManager::RetrieveVehicleFromGarage(FName GarageID, FGuid InstanceID, FString& OutError)
{
	AADGarage* Garage = AADGarage::FindGarage(GetWorld(), GarageID);
	if (!Garage || !Garage->RetrieveVehicle(InstanceID))
	{
		OutError = TEXT("Vehicle is not in that garage.");
		return false;
	}
	Ownership->SetActiveVehicle(InstanceID);
	OnActiveVehicleChanged.Broadcast(InstanceID);
	OnVehicleRetrieved.Broadcast(GarageID, InstanceID);
	OutError.Reset();
	AutoSave();
	return true;
}

bool AADProgressionManager::SaveProgression()
{
	if (!PlayerProgression || !Economy || !Ownership || !Upgrades || !Customization)
	{
		return false;
	}
	UADProgressionSaveGame* Save = Cast<UADProgressionSaveGame>(
		UGameplayStatics::CreateSaveGameObject(UADProgressionSaveGame::StaticClass()));
	if (!Save)
	{
		return false;
	}
	Save->SaveVersion = ProgressionSaveVersion;
	Save->TotalXP = PlayerProgression->GetTotalXP();
	Save->Money = Economy->GetBalance();
	Save->UnlockedIDs = PlayerProgression->GetUnlockedIDs();
	Save->OwnedVehicles = Ownership->GetOwnedVehicles();
	Save->ActiveInstanceID = Ownership->GetActiveInstanceID();
	Save->InstalledUpgrades = Upgrades->BuildSaveRecords();
	Save->Customizations = Customization->BuildSaveRecords();

	TArray<AActor*> GarageActors;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), AADGarage::StaticClass(), GarageActors);
	for (AActor* GarageActor : GarageActors)
	{
		if (AADGarage* Garage = Cast<AADGarage>(GarageActor))
		{
			FADGarageSaveRecord Record;
			Record.GarageID = Garage->GarageID;
			Record.StoredInstanceIDs = Garage->GetStoredVehicles();
			Save->Garages.Add(Record);
		}
	}
	return UGameplayStatics::SaveGameToSlot(Save, ProgressionSaveSlot(), 0);
}

bool AADProgressionManager::LoadProgression()
{
	USaveGame* Loaded = UGameplayStatics::LoadGameFromSlot(ProgressionSaveSlot(), 0);
	UADProgressionSaveGame* Save = Cast<UADProgressionSaveGame>(Loaded);
	if (!Save)
	{
		return false; // Fresh profile: caller seeds starter content.
	}
	if (Save->SaveVersion > ProgressionSaveVersion)
	{
		UE_LOG(LogApexDrive, Warning, TEXT("Progression save v%d is newer than supported v%d; starting fresh."),
			Save->SaveVersion, ProgressionSaveVersion);
		return false;
	}
	if (Save->SaveVersion < ProgressionSaveVersion)
	{
		// Migration point: only v1 exists, so any older payload is legacy.
		UE_LOG(LogApexDrive, Warning, TEXT("Progression save v%d predates v%d; starting fresh (no migrator for legacy)."),
			Save->SaveVersion, ProgressionSaveVersion);
		return false;
	}

	// Sanitize IDs against the live catalogue (dropped with a log, never fatal).
	TArray<FName> KnownUnlocks;
	if (ProgressionConfig)
	{
		for (const FADUnlockDef& Def : ProgressionConfig->UnlockDefs)
		{
			KnownUnlocks.Add(Def.UnlockID);
		}
	}
	TArray<FName> CleanUnlocks;
	for (FName ID : Save->UnlockedIDs)
	{
		if (KnownUnlocks.Contains(ID) && !CleanUnlocks.Contains(ID))
		{
			CleanUnlocks.Add(ID);
		}
	}

	PlayerProgression->LoadState(Save->TotalXP, CleanUnlocks);
	Economy->LoadState(Save->Money);
	// Ownership sanitize: unknown catalogue IDs (removed DLC/test entries)
	// are dropped before they can reach spawning or garage rosters.
	const TArray<FADVehicleCatalogEntry> Catalog = ProgressionConfig
		? ProgressionConfig->VehicleCatalog : TArray<FADVehicleCatalogEntry>();
	Ownership->LoadState(FilterOwnedVehicles(Save->OwnedVehicles, Catalog), Save->ActiveInstanceID);
	Upgrades->LoadRecords(Save->InstalledUpgrades);
	Customization->LoadRecords(Save->Customizations);

	for (const FADGarageSaveRecord& Record : Save->Garages)
	{
		if (AADGarage* Garage = AADGarage::FindGarage(GetWorld(), Record.GarageID))
		{
			// Only restore instances that survived ownership sanitization.
			TArray<FGuid> Valid;
			for (FGuid ID : Record.StoredInstanceIDs)
			{
				if (Ownership->OwnsVehicle(ID))
				{
					Valid.Add(ID);
				}
			}
			Garage->LoadStored(Valid);
		}
	}
	UE_LOG(LogApexDrive, Log, TEXT("Progression loaded (v%d, %d vehicles, level %d)."),
		Save->SaveVersion, Ownership->GetOwnedCount(), PlayerProgression->GetPlayerLevel());
	return true;
}

FADProgressionTelemetry AADProgressionManager::GetTelemetry() const
{
	FADProgressionTelemetry T;
	if (PlayerProgression)
	{
		T.PlayerLevel = PlayerProgression->GetPlayerLevel();
		T.XP = PlayerProgression->GetXP();
		T.XPForNextLevel = PlayerProgression->GetXPForNextLevel();
		T.UnlockCount = PlayerProgression->GetUnlockedIDs().Num();
	}
	if (Economy)
	{
		T.Money = Economy->GetBalance();
	}
	if (Ownership)
	{
		T.OwnedVehicles = Ownership->GetOwnedCount();
		FADOwnedVehicle Active;
		if (Ownership->GetOwnedVehicle(Ownership->GetActiveInstanceID(), Active))
		{
			T.ActiveVehicleID = Active.VehicleID;
		}
	}
	return T;
}

FString AADProgressionManager::GetDebugText() const
{
	const FADProgressionTelemetry T = GetTelemetry();
	FString Text = FString::Printf(TEXT("Progression L%d | XP %d (next %d) | $%d | vehicles %d | unlocks %d"),
		T.PlayerLevel, T.XP, T.XPForNextLevel, T.Money, T.OwnedVehicles, T.UnlockCount);
	if (Upgrades && Ownership)
	{
		for (const FADOwnedVehicle& Owned : Ownership->GetOwnedVehicles())
		{
			Text += FString::Printf(TEXT("\n- %s (%s): %d upgrades"),
				*Owned.VehicleID.ToString(), *Owned.InstanceID.ToString(),
				Upgrades->GetInstalledUpgrades(Owned.InstanceID).Num());
		}
	}
	return Text;
}

void AADProgressionManager::InitializeSubsystems()
{
	PlayerProgression = NewObject<UADPlayerProgression>(this);
	Economy = NewObject<UADEconomy>(this);
	Ownership = NewObject<UADVehicleOwnership>(this);
	Upgrades = NewObject<UADVehicleUpgrades>(this);
	Customization = NewObject<UADVehicleCustomization>(this);

	PlayerProgression->Initialize(ProgressionConfig);
	Economy->Initialize(ProgressionConfig ? ProgressionConfig->StartingMoney : 2000,
		ProgressionConfig ? ProgressionConfig->MaxMoney : 10000000);
	Ownership->Initialize(ProgressionConfig ? ProgressionConfig->MaxOwnedVehicles : 10);
	Upgrades->Initialize(ProgressionConfig ? ProgressionConfig->UpgradeCatalog : TArray<FADUpgradeDef>());
	Customization->Initialize(
		ProgressionConfig ? ProgressionConfig->PaintPalette : TArray<FLinearColor>(),
		ProgressionConfig ? ProgressionConfig->WheelOptions : TArray<FName>(),
		ProgressionConfig ? ProgressionConfig->BodyKitOptions : TArray<FName>(),
		ProgressionConfig ? ProgressionConfig->Presets : TArray<FADCustomizationPreset>());
}

const FADVehicleCatalogEntry* AADProgressionManager::FindVehicleEntry(FName VehicleID) const
{
	if (!ProgressionConfig)
	{
		return nullptr;
	}
	for (const FADVehicleCatalogEntry& Entry : ProgressionConfig->VehicleCatalog)
	{
		if (Entry.VehicleID == VehicleID)
		{
			return &Entry;
		}
	}
	return nullptr;
}

bool AADProgressionManager::ValidateAcquisition(const FADVehicleCatalogEntry& Entry, FString& OutError) const
{
	if (!Ownership || Ownership->IsAtCapacity())
	{
		OutError = TEXT("Garage ownership is full.");
		return false;
	}
	const int32 Level = PlayerProgression ? PlayerProgression->GetPlayerLevel() : 1;
	if (Level < Entry.RequiredPlayerLevel)
	{
		OutError = FString::Printf(TEXT("Requires player level %d."), Entry.RequiredPlayerLevel);
		return false;
	}
	if (!Entry.RequiredUnlockID.IsNone()
		&& (!PlayerProgression || !PlayerProgression->HasUnlock(Entry.RequiredUnlockID)))
	{
		OutError = TEXT("Requires an unlock.");
		return false;
	}
	if (!Economy || !Economy->CanAfford(Entry.Price))
	{
		OutError = TEXT("Insufficient funds.");
		return false;
	}
	OutError.Reset();
	return true;
}

void AADProgressionManager::AutoSave()
{
	if (bAutoSave)
	{
		SaveProgression();
	}
}

TArray<FADOwnedVehicle> AADProgressionManager::FilterOwnedVehicles(const TArray<FADOwnedVehicle>& Records,
	const TArray<FADVehicleCatalogEntry>& Catalog)
{
	TSet<FName> KnownIDs;
	for (const FADVehicleCatalogEntry& Entry : Catalog)
	{
		KnownIDs.Add(Entry.VehicleID);
	}
	TArray<FADOwnedVehicle> Clean;
	for (const FADOwnedVehicle& Record : Records)
	{
		if (Record.IsValidRecord() && KnownIDs.Contains(Record.VehicleID))
		{
			Clean.Add(Record);
		}
		else
		{
			UE_LOG(LogApexDrive, Warning, TEXT("Save sanitize: dropped unknown vehicle %s."),
				*Record.VehicleID.ToString());
		}
	}
	return Clean;
}
