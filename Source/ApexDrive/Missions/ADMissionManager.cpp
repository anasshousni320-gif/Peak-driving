// ADMissionManager.cpp - Implementation of AADMissionManager.
// Location: Source/ApexDrive/Missions/ADMissionManager.cpp
#include "Missions/ADMissionManager.h"

#include "ApexDrive.h" // LogApexDrive
#include "Missions/ADMissionDefinition.h"
#include "Missions/ADMissionRuntime.h"
#include "Missions/ADMissionObjective.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Actor.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

AADMissionManager::AADMissionManager()
{
	// Throttled mission updates (10 Hz): location/speed/timer objectives do
	// not need per-frame precision, and idle managers cost one branch.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f;
}

void AADMissionManager::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!IsValid(ActiveRuntime) || !ActiveRuntime->IsRunning())
	{
		return;
	}
	APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(GetWorld(), 0);
	ActiveRuntime->Update(DeltaSeconds, PlayerPawn);
}

AADMissionManager* AADMissionManager::Get(const UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}
	return Cast<AADMissionManager>(UGameplayStatics::GetActorOfClass(World, AADMissionManager::StaticClass()));
}

void AADMissionManager::RegisterMission(UADMissionDefinition* Definition)
{
	if (!IsValid(Definition))
	{
		UE_LOG(LogApexDrive, Warning, TEXT("RegisterMission called with null definition."));
		return;
	}
	FString ValidationError;
	if (!Definition->ValidateDefinition(ValidationError))
	{
		UE_LOG(LogApexDrive, Warning, TEXT("RegisterMission rejected invalid definition: %s"), *ValidationError);
		return;
	}
	if (MissionDefinitionsByID.Contains(Definition->MissionID))
	{
		return; // Idempotent: re-registration (e.g. BeginPlay + streaming) is a no-op.
	}
	MissionDefinitionsByID.Add(Definition->MissionID, Definition);
	MissionStates.Add(Definition->MissionID, EADMissionState::Locked);
}

EADMissionState AADMissionManager::GetMissionState(FName MissionID) const
{
	if (const EADMissionState* Found = MissionStates.Find(MissionID))
	{
		return *Found;
	}
	return EADMissionState::Locked;
}

bool AADMissionManager::CanStartMission(FName MissionID) const
{
	if (IsValid(ActiveRuntime) && ActiveRuntime->IsRunning())
	{
		return false; // Step 8: single active mission.
	}
	return GetMissionState(MissionID) == EADMissionState::Available
		&& MissionDefinitionsByID.Contains(MissionID);
}

FName AADMissionManager::GetActiveMissionID() const
{
	if (IsValid(ActiveRuntime) && ActiveRuntime->IsRunning())
	{
		return ActiveRuntime->GetMissionID();
	}
	return NAME_None;
}

TArray<FName> AADMissionManager::GetCompletedMissionIDs() const
{
	TArray<FName> Completed;
	for (const TPair<FName, EADMissionState>& Pair : MissionStates)
	{
		if (Pair.Value == EADMissionState::Completed)
		{
			Completed.Add(Pair.Key);
		}
	}
	Completed.Sort([](const FName& A, const FName& B) { return A.LexicalLess(B); });
	return Completed;
}

TArray<FADMissionSaveData> AADMissionManager::GetSaveSnapshot() const
{
	TArray<FADMissionSaveData> Snapshot;
	for (const TPair<FName, EADMissionState>& Pair : MissionStates)
	{
		FADMissionSaveData Record;
		Record.MissionID = Pair.Key;
		Record.State = Pair.Value;
		Snapshot.Add(Record);
	}
	Snapshot.Sort([](const FADMissionSaveData& A, const FADMissionSaveData& B)
		{ return A.MissionID.LexicalLess(B.MissionID); });
	return Snapshot;
}

FADMissionTelemetry AADMissionManager::GetActiveTelemetry() const
{
	if (IsValid(ActiveRuntime) && ActiveRuntime->IsRunning())
	{
		return ActiveRuntime->BuildTelemetry();
	}
	FADMissionTelemetry Idle;
	Idle.MissionState = EADMissionState::Locked;
	return Idle;
}

bool AADMissionManager::StartMission(FName MissionID)
{
	if (!CanStartMission(MissionID))
	{
		UE_LOG(LogApexDrive, Warning, TEXT("StartMission %s rejected (state %d, active %s)."),
			*MissionID.ToString(), static_cast<int32>(GetMissionState(MissionID)),
			IsValid(ActiveRuntime) && ActiveRuntime->IsRunning() ? TEXT("busy") : TEXT("idle"));
		return false;
	}

	UADMissionRuntime* Runtime = NewObject<UADMissionRuntime>(this);
	if (!Runtime || !Runtime->Initialize(MissionDefinitionsByID.FindChecked(MissionID)))
	{
		return false;
	}
	Runtime->OnRuntimeFinished.AddDynamic(this, &AADMissionManager::HandleRuntimeFinished);
	Runtime->OnObjectiveChanged.AddDynamic(this, &AADMissionManager::HandleObjectiveChanged);

	ActiveRuntime = Runtime;
	LastFinishReason.Reset();
	SetMissionState(MissionID, EADMissionState::Active);
	ActiveRuntime->Start(GetWorld());
	return true;
}

bool AADMissionManager::CancelActiveMission()
{
	if (!IsValid(ActiveRuntime) || !ActiveRuntime->IsRunning())
	{
		return false;
	}
	const FName MissionID = ActiveRuntime->GetMissionID();
	ActiveRuntime->Cancel();
	ActiveRuntime->OnRuntimeFinished.RemoveDynamic(this, &AADMissionManager::HandleRuntimeFinished);
	ActiveRuntime->OnObjectiveChanged.RemoveDynamic(this, &AADMissionManager::HandleObjectiveChanged);
	ActiveRuntime = nullptr;
	LastFinishReason = TEXT("Mission cancelled.");
	SetMissionState(MissionID, EADMissionState::Cancelled);
	EvaluateAvailability();
	return true;
}

bool AADMissionManager::RestartMission(FName MissionID)
{
	const UADMissionDefinition* const* DefPtr = MissionDefinitionsByID.Find(MissionID);
	if (!DefPtr || !IsValid(*DefPtr))
	{
		return false;
	}
	const EADMissionState Current = GetMissionState(MissionID);
	if (!ADMissionStateIsTerminal(Current) || !(*DefPtr)->bAllowRestart)
	{
		return false;
	}
	if (IsValid(ActiveRuntime) && ActiveRuntime->IsRunning())
	{
		return false;
	}
	if (!SetMissionState(MissionID, EADMissionState::Available))
	{
		return false;
	}
	return StartMission(MissionID);
}

void AADMissionManager::EvaluateAvailability()
{
	for (const TPair<FName, TObjectPtr<UADMissionDefinition>>& Pair : MissionDefinitionsByID)
	{
		const FName MissionID = Pair.Key;
		const EADMissionState Current = GetMissionState(MissionID);
		if (Current == EADMissionState::Active || ADMissionStateIsTerminal(Current))
		{
			continue; // Running and finished runs never auto-change.
		}
		const bool bPrereqsMet = EvaluatePrerequisites(Pair.Value);
		if (bPrereqsMet && Current == EADMissionState::Locked)
		{
			SetMissionState(MissionID, EADMissionState::Available);
		}
		else if (!bPrereqsMet && Current == EADMissionState::Available)
		{
			SetMissionState(MissionID, EADMissionState::Locked);
		}
	}
}

void AADMissionManager::ReportPlayerDamage(float DamageAmount)
{
	if (IsValid(ActiveRuntime) && ActiveRuntime->IsRunning() && DamageAmount > 0.0f)
	{
		ActiveRuntime->ReportDamage(DamageAmount);
	}
}

void AADMissionManager::SetObjectiveTarget(FName MissionID, FName ObjectiveID, AActor* TargetActor)
{
	if (IsValid(ActiveRuntime) && ActiveRuntime->IsRunning()
		&& ActiveRuntime->GetMissionID() == MissionID)
	{
		ActiveRuntime->SetObjectiveTarget(ObjectiveID, TargetActor);
	}
}

void AADMissionManager::SetCustomFlag(FName FlagName, bool bValue)
{
	if (FlagName.IsNone())
	{
		return;
	}
	CustomFlags.Add(FlagName, bValue);
	EvaluateAvailability();
}

void AADMissionManager::BeginPlay()
{
	Super::BeginPlay();

	// Copy: RegisterMission only touches the maps, never the source array.
	const TArray<TObjectPtr<UADMissionDefinition>> Definitions = MissionDefinitions;
	for (UADMissionDefinition* Definition : Definitions)
	{
		RegisterMission(Definition);
	}
	EvaluateAvailability();

	UE_LOG(LogApexDrive, Log, TEXT("Mission manager ready (%d missions)."), MissionDefinitionsByID.Num());
}

void AADMissionManager::EndPlay(EEndPlayReason::Type EndPlayReason)
{
	// Clean shutdown: no stale runtime, no dangling delegate bindings.
	if (IsValid(ActiveRuntime))
	{
		ActiveRuntime->OnRuntimeFinished.RemoveDynamic(this, &AADMissionManager::HandleRuntimeFinished);
		ActiveRuntime->OnObjectiveChanged.RemoveDynamic(this, &AADMissionManager::HandleObjectiveChanged);
		if (ActiveRuntime->IsRunning())
		{
			ActiveRuntime->Stop();
		}
		ActiveRuntime = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

bool AADMissionManager::SetMissionState(FName MissionID, EADMissionState NewState)
{
	const EADMissionState Current = GetMissionState(MissionID);
	if (Current == NewState)
	{
		return true;
	}
	if (!ADMissionCanTransition(Current, NewState))
	{
		UE_LOG(LogApexDrive, Warning, TEXT("Mission %s: illegal state transition %d -> %d."),
			*MissionID.ToString(), static_cast<int32>(Current), static_cast<int32>(NewState));
		return false;
	}
	MissionStates.Add(MissionID, NewState);
	UE_LOG(LogApexDrive, Log, TEXT("Mission %s: %d -> %d."),
		*MissionID.ToString(), static_cast<int32>(Current), static_cast<int32>(NewState));
	OnMissionStateChanged.Broadcast(MissionID, NewState);
	return true;
}

const UADMissionDefinition* AADMissionManager::FindDefinition(FName MissionID) const
{
	if (const TObjectPtr<UADMissionDefinition>* Found = MissionDefinitionsByID.Find(MissionID))
	{
		return *Found;
	}
	return nullptr;
}

bool AADMissionManager::EvaluatePrerequisites(const UADMissionDefinition* Definition) const
{
	if (!IsValid(Definition) || Definition->Prerequisites.Num() == 0)
	{
		return true;
	}
	for (const FADMissionPrerequisite& Prereq : Definition->Prerequisites)
	{
		switch (Prereq.Type)
		{
		case EADMissionPrerequisiteType::CompletedMission:
			if (GetMissionState(Prereq.MissionID) != EADMissionState::Completed)
			{
				return false;
			}
			break;
		case EADMissionPrerequisiteType::MinCompletedCount:
			if (GetCompletedMissionIDs().Num() < Prereq.Count)
			{
				return false;
			}
			break;
		case EADMissionPrerequisiteType::CustomFlag:
		{
			const bool* FlagValue = CustomFlags.Find(Prereq.CustomFlag);
			if (!FlagValue || !*FlagValue)
			{
				return false;
			}
			break;
		}
		default:
			return false;
		}
	}
	return true;
}

void AADMissionManager::HandleRuntimeFinished(FName MissionID, bool bSuccess, const FString& Reason)
{
	LastFinishReason = Reason;
	if (IsValid(ActiveRuntime))
	{
		ActiveRuntime->OnRuntimeFinished.RemoveDynamic(this, &AADMissionManager::HandleRuntimeFinished);
		ActiveRuntime->OnObjectiveChanged.RemoveDynamic(this, &AADMissionManager::HandleObjectiveChanged);
		ActiveRuntime = nullptr;
	}
	SetMissionState(MissionID, bSuccess ? EADMissionState::Completed : EADMissionState::Failed);

	if (bSuccess)
	{
		if (const UADMissionDefinition* Definition = FindDefinition(MissionID))
		{
			OnMissionReward.Broadcast(MissionID, Definition->Rewards);
		}
	}
	EvaluateAvailability();
}

void AADMissionManager::HandleObjectiveChanged(FName MissionID, FName ObjectiveID, EADMissionObjectiveState NewState)
{
	OnObjectiveUpdated.Broadcast(MissionID, ObjectiveID, NewState);
}
