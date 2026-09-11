// ADMissionRuntime.cpp - Implementation of UADMissionRuntime.
// Location: Source/ApexDrive/Missions/ADMissionRuntime.cpp
#include "Missions/ADMissionRuntime.h"

#include "ApexDrive.h" // LogApexDrive
#include "Missions/ADMissionDefinition.h"
#include "Missions/ADMissionObjective.h"
#include "GameFramework/Pawn.h"
#include "Engine/World.h"

bool UADMissionRuntime::Initialize(UADMissionDefinition* InDefinition)
{
	if (!IsValid(InDefinition))
	{
		UE_LOG(LogApexDrive, Warning, TEXT("Mission runtime init failed: null definition."));
		return false;
	}
	FString ValidationError;
	if (!InDefinition->ValidateDefinition(ValidationError))
	{
		UE_LOG(LogApexDrive, Warning, TEXT("Mission runtime init failed: %s"), *ValidationError);
		return false;
	}

	Definition = InDefinition;
	Objectives.Reset();
	for (const FADMissionObjectiveDef& ObjectiveDef : Definition->Objectives)
	{
		UADMissionObjective* Objective = UADMissionObjective::CreateObjectiveForDef(ObjectiveDef, this);
		if (Objective)
		{
			Objectives.Add(Objective);
		}
	}
	ActiveNormalIndex = -1;
	ElapsedSeconds = 0.0f;
	AccumulatedDamage = 0.0f;
	bRunning = false;
	bFinished = false;
	bSuccess = false;
	FailureReason.Reset();
	return Objectives.Num() > 0;
}

void UADMissionRuntime::Start(UWorld* World)
{
	if (bRunning || !IsValid(Definition))
	{
		return;
	}
	CachedWorld = World;
	bRunning = true;
	bFinished = false;
	bSuccess = false;
	ElapsedSeconds = 0.0f;

	// Constraints guard the whole run; the first normal objective opens.
	for (UADMissionObjective* Objective : Objectives)
	{
		if (IsValid(Objective) && Objective->IsConstraintObjective())
		{
			Objective->Activate(World);
		}
	}
	AdvanceSequence(World);

	UE_LOG(LogApexDrive, Log, TEXT("Mission %s started (%d objectives)."),
		*GetMissionID().ToString(), Objectives.Num());
}

void UADMissionRuntime::Update(float DeltaSeconds, APawn* PlayerPawn)
{
	if (!bRunning || bFinished)
	{
		return;
	}
	ElapsedSeconds += DeltaSeconds;

	if (CheckGlobalFailure(PlayerPawn))
	{
		return;
	}

	UADMissionObjective* ActiveObjective = GetActiveObjective();
	if (IsValid(ActiveObjective))
	{
		ActiveObjective->UpdateObjective(DeltaSeconds, PlayerPawn);

		if (ActiveObjective->GetObjectiveState() == EADMissionObjectiveState::Completed)
		{
			OnObjectiveChanged.Broadcast(GetMissionID(), ActiveObjective->GetObjectiveID(),
				EADMissionObjectiveState::Completed);
			AdvanceSequence(CachedWorld);
		}
		else if (ActiveObjective->GetObjectiveState() == EADMissionObjectiveState::Failed)
		{
			FinishWithFailure(ActiveObjective->GetStatusText());
		}
	}

	// A constraint failing mid-run fails the mission even between objectives.
	for (UADMissionObjective* Objective : Objectives)
	{
		if (IsValid(Objective) && Objective->IsConstraintObjective()
			&& Objective->GetObjectiveState() == EADMissionObjectiveState::Failed)
		{
			FinishWithFailure(Objective->GetStatusText());
			return;
		}
	}
}

void UADMissionRuntime::Stop()
{
	for (UADMissionObjective* Objective : Objectives)
	{
		if (IsValid(Objective) && Objective->GetObjectiveState() == EADMissionObjectiveState::Active)
		{
			Objective->Deactivate();
		}
	}
	bRunning = false;
}

void UADMissionRuntime::Cancel()
{
	if (!bRunning || bFinished)
	{
		return;
	}
	Stop();
	bFinished = true;
	bSuccess = false;
	FailureReason = TEXT("Mission cancelled.");
}

void UADMissionRuntime::ReportDamage(float DamageAmount)
{
	if (!bRunning || bFinished || DamageAmount <= 0.0f)
	{
		return;
	}
	AccumulatedDamage += DamageAmount;
	for (UADMissionObjective* Objective : Objectives)
	{
		if (IsValid(Objective) && Objective->GetObjectiveState() == EADMissionObjectiveState::Active)
		{
			Objective->ReportDamage(DamageAmount);
		}
	}
}

void UADMissionRuntime::SetObjectiveTarget(FName ObjectiveID, AActor* TargetActor)
{
	for (UADMissionObjective* Objective : Objectives)
	{
		if (IsValid(Objective) && Objective->GetObjectiveID() == ObjectiveID)
		{
			Objective->SetTargetActor(TargetActor);
			return;
		}
	}
	UE_LOG(LogApexDrive, Warning, TEXT("SetObjectiveTarget: mission %s has no objective %s."),
		*GetMissionID().ToString(), *ObjectiveID.ToString());
}

FName UADMissionRuntime::GetMissionID() const
{
	return IsValid(Definition) ? Definition->MissionID : NAME_None;
}

UADMissionObjective* UADMissionRuntime::GetActiveObjective() const
{
	if (Objectives.IsValidIndex(ActiveNormalIndex))
	{
		return Objectives[ActiveNormalIndex];
	}
	return nullptr;
}

float UADMissionRuntime::GetRemainingSeconds() const
{
	if (!IsValid(Definition) || Definition->TimeLimitSeconds <= 0.0f)
	{
		return -1.0f;
	}
	return FMath::Max(Definition->TimeLimitSeconds - ElapsedSeconds, 0.0f);
}

FADMissionTelemetry UADMissionRuntime::BuildTelemetry() const
{
	FADMissionTelemetry Telemetry;
	Telemetry.MissionID = GetMissionID();
	Telemetry.MissionState = EADMissionState::Active;
	Telemetry.ElapsedSeconds = ElapsedSeconds;
	Telemetry.RemainingSeconds = GetRemainingSeconds();
	Telemetry.FailureReason = FailureReason;
	Telemetry.TotalObjectiveCount = Objectives.Num();

	int32 CompletedCount = 0;
	for (const UADMissionObjective* Objective : Objectives)
	{
		if (IsValid(Objective) && Objective->GetObjectiveState() == EADMissionObjectiveState::Completed)
		{
			++CompletedCount;
		}
	}
	Telemetry.CompletedObjectiveCount = CompletedCount;

	if (const UADMissionObjective* ActiveObjective = GetActiveObjective())
	{
		Telemetry.ActiveObjectiveID = ActiveObjective->GetObjectiveID();
		Telemetry.ActiveObjectiveState = ActiveObjective->GetObjectiveState();
		Telemetry.ObjectiveProgress01 = ActiveObjective->GetProgress01();
	}
	return Telemetry;
}

void UADMissionRuntime::AdvanceSequence(UWorld* World)
{
	// Deactivate the finished normal objective (completed already reported).
	if (Objectives.IsValidIndex(ActiveNormalIndex))
	{
		if (UADMissionObjective* Previous = Objectives[ActiveNormalIndex])
		{
			if (Previous->GetObjectiveState() != EADMissionObjectiveState::Inactive)
			{
				Previous->Deactivate();
			}
		}
	}

	// Find the next pending normal objective.
	ActiveNormalIndex = -1;
	for (int32 Index = 0; Index < Objectives.Num(); ++Index)
	{
		UADMissionObjective* Objective = Objectives[Index];
		if (IsValid(Objective) && !Objective->IsConstraintObjective()
			&& Objective->GetObjectiveState() == EADMissionObjectiveState::Inactive)
		{
			ActiveNormalIndex = Index;
			break;
		}
	}

	if (ActiveNormalIndex < 0)
	{
		FinishSuccessfully();
		return;
	}

	UADMissionObjective* Next = Objectives[ActiveNormalIndex];
	Next->Activate(World ? World : CachedWorld);
	OnObjectiveChanged.Broadcast(GetMissionID(), Next->GetObjectiveID(), EADMissionObjectiveState::Active);
}

void UADMissionRuntime::FinishSuccessfully()
{
	if (bFinished)
	{
		return;
	}
	Stop();
	bFinished = true;
	bSuccess = true;
	FailureReason.Reset();
	UE_LOG(LogApexDrive, Log, TEXT("Mission %s completed in %.1fs."), *GetMissionID().ToString(), ElapsedSeconds);
	OnRuntimeFinished.Broadcast(GetMissionID(), true, FailureReason);
}

void UADMissionRuntime::FinishWithFailure(const FString& Reason)
{
	if (bFinished)
	{
		return;
	}
	Stop();
	bFinished = true;
	bSuccess = false;
	FailureReason = Reason.IsEmpty() ? TEXT("Mission failed.") : Reason;
	UE_LOG(LogApexDrive, Log, TEXT("Mission %s failed: %s"), *GetMissionID().ToString(), *FailureReason);
	OnRuntimeFinished.Broadcast(GetMissionID(), false, FailureReason);
}

bool UADMissionRuntime::CheckGlobalFailure(APawn* /*PlayerPawn*/)
{
	if (IsValid(Definition) && Definition->TimeLimitSeconds > 0.0f && ElapsedSeconds >= Definition->TimeLimitSeconds)
	{
		FinishWithFailure(TEXT("Time expired."));
		return true;
	}
	return false;
}
