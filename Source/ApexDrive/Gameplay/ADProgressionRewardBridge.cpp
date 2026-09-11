// ADProgressionRewardBridge.cpp - Implementation of AADProgressionRewardBridge.
// Location: Source/ApexDrive/Gameplay/ADProgressionRewardBridge.cpp
#include "Gameplay/ADProgressionRewardBridge.h"

#include "ApexDrive.h" // LogApexDrive
#include "Missions/ADMissionManager.h"
#include "Police/ADPoliceManager.h"
#include "Police/ADEventManager.h"
#include "Progression/ADProgressionManager.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

AADProgressionRewardBridge::AADProgressionRewardBridge()
{
	PrimaryActorTick.bCanEverTick = false;
}

void AADProgressionRewardBridge::BeginPlay()
{
	Super::BeginPlay();
	UWorld* World = GetWorld();

	ProgressionManager = AADProgressionManager::Get(World);
	if (AADMissionManager* Missions = AADMissionManager::Get(World))
	{
		Missions->OnMissionReward.AddDynamic(this, &AADProgressionRewardBridge::HandleMissionReward);
		Missions->OnMissionStateChanged.AddDynamic(this, &AADProgressionRewardBridge::HandleMissionStateChanged);
	}
	if (AADPoliceManager* Police = AADPoliceManager::Get(World))
	{
		Police->OnPursuitChanged.AddDynamic(this, &AADProgressionRewardBridge::HandlePursuitChanged);
	}
	if (ADEventManager* Events = ADEventManager::Get(World))
	{
		Events->OnEventStateChanged.AddDynamic(this, &AADProgressionRewardBridge::HandleEventStateChanged);
	}
	if (!ProgressionManager.IsValid())
	{
		UE_LOG(LogApexDrive, Warning, TEXT("Progression reward bridge %s: no progression manager; rewards idle."), *GetName());
	}
}

void AADProgressionRewardBridge::EndPlay(EEndPlayReason::Type EndPlayReason)
{
	UWorld* World = GetWorld();
	if (AADMissionManager* Missions = AADMissionManager::Get(World))
	{
		Missions->OnMissionReward.RemoveDynamic(this, &AADProgressionRewardBridge::HandleMissionReward);
		Missions->OnMissionStateChanged.RemoveDynamic(this, &AADProgressionRewardBridge::HandleMissionStateChanged);
	}
	if (AADPoliceManager* Police = AADPoliceManager::Get(World))
	{
		Police->OnPursuitChanged.RemoveDynamic(this, &AADProgressionRewardBridge::HandlePursuitChanged);
	}
	if (ADEventManager* Events = ADEventManager::Get(World))
	{
		Events->OnEventStateChanged.RemoveDynamic(this, &AADProgressionRewardBridge::HandleEventStateChanged);
	}
	ProgressionManager = nullptr;
	Super::EndPlay(EndPlayReason);
}

void AADProgressionRewardBridge::HandleMissionReward(FName MissionID, const FADMissionReward& Reward)
{
	AADProgressionManager* Manager = ProgressionManager.Get();
	if (!IsValid(Manager))
	{
		return;
	}
	UE_LOG(LogApexDrive, Log, TEXT("Mission %s reward: $%d, rep %d, %d unlocks."),
		*MissionID.ToString(), Reward.MoneyAmount, Reward.ReputationAmount, Reward.UnlockIDs.Num());

	if (Reward.MoneyAmount > 0)
	{
		Manager->EarnMoney(Reward.MoneyAmount);
	}
	// Completion XP comes from the manager's mission table (record first).
	Manager->RecordMissionCompleted(MissionID);
	for (FName UnlockID : Reward.UnlockIDs)
	{
		if (UnlockID.IsNone())
		{
			continue;
		}
		// Vehicle-gated IDs grant ownership; everything else is an unlock.
		FGuid GrantedInstance;
		FString Error;
		TSubclassOf<AActor> UnusedClass;
		if (Manager->GetVehiclePawnClass(UnlockID, UnusedClass))
		{
			if (!Manager->GrantVehicle(UnlockID, GrantedInstance, Error))
			{
				UE_LOG(LogApexDrive, Warning, TEXT("Vehicle reward %s failed: %s"), *UnlockID.ToString(), *Error);
			}
		}
		else
		{
			Manager->GrantUnlock(UnlockID);
		}
	}
}

void AADProgressionRewardBridge::HandleMissionStateChanged(FName MissionID, EADMissionState NewState)
{
	AADProgressionManager* Manager = ProgressionManager.Get();
	if (!IsValid(Manager) || NewState != EADMissionState::Completed)
	{
		return;
	}
	// Rewards arrive on OnMissionReward; completion alone still counts XP
	// when a mission completes without a reward payload path.
	Manager->RecordMissionCompleted(MissionID);
}

void AADProgressionRewardBridge::HandlePursuitChanged(bool bPursuitActive, int32 /*PursuerCount*/)
{
	AADProgressionManager* Manager = ProgressionManager.Get();
	if (!IsValid(Manager))
	{
		return;
	}
	if (bPursuitActive)
	{
		bHadHeat = true;
		return;
	}
	if (bHadHeat)
	{
		bHadHeat = false;
		Manager->GrantPoliceEscapeReward();
	}
}

void AADProgressionRewardBridge::HandleEventStateChanged(FName /*EventID*/, EADDynamicEventState NewState, EADDynamicEventType /*Type*/)
{
	AADProgressionManager* Manager = ProgressionManager.Get();
	if (IsValid(Manager) && NewState == EADDynamicEventState::Completed)
	{
		Manager->GrantEventReward();
	}
}
