// ADPoliceMissionBridge.cpp - Implementation of AADPoliceMissionBridge.
// Location: Source/ApexDrive/Gameplay/ADPoliceMissionBridge.cpp
#include "Gameplay/ADPoliceMissionBridge.h"

#include "ApexDrive.h" // LogApexDrive
#include "Missions/ADMissionManager.h"
#include "Police/ADPoliceManager.h"
#include "Police/ADPoliceTypes.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

AADPoliceMissionBridge::AADPoliceMissionBridge()
{
	PrimaryActorTick.bCanEverTick = false;
}

void AADPoliceMissionBridge::BeginPlay()
{
	Super::BeginPlay();

	AADMissionManager* Missions = AADMissionManager::Get(GetWorld());
	AADPoliceManager* Police = AADPoliceManager::Get(GetWorld());
	MissionManager = Missions;
	PoliceManager = Police;

	if (!IsValid(Missions) || !IsValid(Police))
	{
		UE_LOG(LogApexDrive, Warning, TEXT("Police mission bridge %s: missing %s%s; bridge idle."),
			*GetName(),
			IsValid(Missions) ? TEXT("") : TEXT("mission manager "),
			IsValid(Police) ? TEXT("") : TEXT("police manager"));
		return;
	}
	Missions->OnMissionStateChanged.AddDynamic(this, &AADPoliceMissionBridge::HandleMissionStateChanged);
	UE_LOG(LogApexDrive, Log, TEXT("Police mission bridge ready (%d watched missions)."), WatchedMissions.Num());
}

void AADPoliceMissionBridge::EndPlay(EEndPlayReason::Type EndPlayReason)
{
	if (AADMissionManager* Missions = MissionManager.Get())
	{
		Missions->OnMissionStateChanged.RemoveDynamic(this, &AADPoliceMissionBridge::HandleMissionStateChanged);
	}
	MissionManager = nullptr;
	PoliceManager = nullptr;
	Super::EndPlay(EndPlayReason);
}

void AADPoliceMissionBridge::HandleMissionStateChanged(FName MissionID, EADMissionState NewState)
{
	AADPoliceManager* Police = PoliceManager.Get();
	if (!IsValid(Police) || !IsWatched(MissionID))
	{
		return;
	}
	float Heat = 0.0f;
	if (NewState == EADMissionState::Active)
	{
		Heat = StartHeat;
	}
	else if (NewState == EADMissionState::Failed)
	{
		Heat = FailHeat;
	}
	if (Heat <= 0.0f)
	{
		return;
	}
	FADIncidentReport Report;
	Report.Type = EADIncidentType::MissionIncident;
	Report.HeatAmount = Heat;
	Report.bPlayerInvolved = true;
	if (APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(GetWorld(), 0))
	{
		Report.Location = PlayerPawn->GetActorLocation();
	}
	Police->ReportIncident(Report);
}

bool AADPoliceMissionBridge::IsWatched(FName MissionID) const
{
	return WatchedMissions.Num() == 0 || WatchedMissions.Contains(MissionID);
}
