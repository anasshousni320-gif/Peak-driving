// ADMissionDebugComponent.cpp - Implementation of UADMissionDebugComponent.
// Location: Source/ApexDrive/Missions/ADMissionDebugComponent.cpp
#include "Missions/ADMissionDebugComponent.h"

#include "ApexDrive.h" // LogApexDrive
#include "Core/ADDeveloperSettings.h"
#include "Missions/ADMissionManager.h"
#include "Missions/ADMissionRuntime.h"
#include "Missions/ADMissionObjective.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

namespace
{
	constexpr int32 ADMissionDebugScreenKey = 9001;
}

UADMissionDebugComponent::UADMissionDebugComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.25f;
#if UE_BUILD_SHIPPING
	PrimaryComponentTick.bCanEverTick = false;
#endif
}

void UADMissionDebugComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

#if UE_BUILD_SHIPPING
	return;
#else
	if (!bEnableMissionDebug)
	{
		return;
	}
	const UADDeveloperSettings* DevSettings = GetDefault<UADDeveloperSettings>();
	if (!DevSettings || !DevSettings->bShowDebugOverlays)
	{
		return;
	}
	AADMissionManager* Manager = CachedManager.Get();
	if (!IsValid(Manager))
	{
		Manager = AADMissionManager::Get(GetWorld());
		CachedManager = Manager;
	}
	if (!IsValid(Manager))
	{
		return;
	}
	LastTelemetry = Manager->GetActiveTelemetry();
	DrawDebugBlock(Manager);
#endif
}

void UADMissionDebugComponent::BeginPlay()
{
	Super::BeginPlay();
#if !UE_BUILD_SHIPPING
	if (AADMissionManager* Manager = AADMissionManager::Get(GetWorld()))
	{
		CachedManager = Manager;
		Manager->OnMissionStateChanged.AddDynamic(this, &UADMissionDebugComponent::HandleMissionStateChanged);
		Manager->OnObjectiveUpdated.AddDynamic(this, &UADMissionDebugComponent::HandleObjectiveUpdated);
	}
#endif
}

void UADMissionDebugComponent::EndPlay(EEndPlayReason::Type EndPlayReason)
{
#if !UE_BUILD_SHIPPING
	if (AADMissionManager* Manager = CachedManager.Get())
	{
		Manager->OnMissionStateChanged.RemoveDynamic(this, &UADMissionDebugComponent::HandleMissionStateChanged);
		Manager->OnObjectiveUpdated.RemoveDynamic(this, &UADMissionDebugComponent::HandleObjectiveUpdated);
	}
	CachedManager = nullptr;
#endif
	Super::EndPlay(EndPlayReason);
}

void UADMissionDebugComponent::HandleMissionStateChanged(FName MissionID, EADMissionState NewState)
{
	UE_LOG(LogApexDrive, Log, TEXT("[MissionDebug] %s -> %d."), *MissionID.ToString(), static_cast<int32>(NewState));
}

void UADMissionDebugComponent::HandleObjectiveUpdated(FName MissionID, FName ObjectiveID, EADMissionObjectiveState NewState)
{
	UE_LOG(LogApexDrive, Log, TEXT("[MissionDebug] %s / %s -> %d."),
		*MissionID.ToString(), *ObjectiveID.ToString(), static_cast<int32>(NewState));
}

void UADMissionDebugComponent::DrawDebugBlock(AADMissionManager* Manager)
{
	if (!GEngine || !IsValid(Manager))
	{
		return;
	}
	const FName ActiveID = Manager->GetActiveMissionID();
	FString Text;
	if (ActiveID.IsNone())
	{
		const TArray<FName> Completed = Manager->GetCompletedMissionIDs();
		Text = FString::Printf(TEXT("Missions: idle | completed %d"), Completed.Num());
	}
	else
	{
		const FString TimerText = LastTelemetry.RemainingSeconds >= 0.0f
			? FString::Printf(TEXT("%.0fs left"), LastTelemetry.RemainingSeconds)
			: TEXT("no timer");
		FString ObjectiveText = TEXT("-");
		if (UADMissionRuntime* Runtime = Manager->GetActiveRuntime())
		{
			if (UADMissionObjective* Objective = Runtime->GetActiveObjective())
			{
				ObjectiveText = FString::Printf(TEXT("%s (%.0f%%) %s"),
					*Objective->GetObjectiveID().ToString(),
					Objective->GetProgress01() * 100.0f,
					*Objective->GetStatusText());
			}
		}
		Text = FString::Printf(TEXT("Mission %s | %.1fs | %s\n> %s"),
			*ActiveID.ToString(), LastTelemetry.ElapsedSeconds, *TimerText, *ObjectiveText);
		if (!LastTelemetry.FailureReason.IsEmpty())
		{
			Text += FString::Printf(TEXT("\n! %s"), *LastTelemetry.FailureReason);
		}
	}
	GEngine->AddOnScreenDebugMessage(ADMissionDebugScreenKey, 0.3f, FColor::Yellow, Text);
}
