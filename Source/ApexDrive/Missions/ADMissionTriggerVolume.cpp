// ADMissionTriggerVolume.cpp - Implementation of AADMissionTriggerVolume.
// Location: Source/ApexDrive/Missions/ADMissionTriggerVolume.cpp
#include "Missions/ADMissionTriggerVolume.h"

#include "ApexDrive.h" // LogApexDrive
#include "Missions/ADMissionDefinition.h"
#include "Missions/ADMissionManager.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Actor.h"
#include "Engine/World.h"

#if !UE_BUILD_SHIPPING
#include "Core/ADDeveloperSettings.h"
#include "DrawDebugHelpers.h"
#endif

AADMissionTriggerVolume::AADMissionTriggerVolume()
{
	PrimaryActorTick.bCanEverTick = false;
}

void AADMissionTriggerVolume::BeginPlay()
{
	Super::BeginPlay();

	OnActorBeginOverlap.AddDynamic(this, &AADMissionTriggerVolume::HandleBeginOverlap);

	if (!IsValid(MissionDefinition))
	{
		UE_LOG(LogApexDrive, Warning, TEXT("Mission trigger %s has no MissionDefinition; it will never fire."),
			*GetName());
	}

#if !UE_BUILD_SHIPPING
	if (const UADDeveloperSettings* DevSettings = GetDefault<UADDeveloperSettings>())
	{
		if (DevSettings->bShowDebugOverlays)
		{
			const FBox Bounds = GetComponentsBoundingBox();
			DrawDebugBox(GetWorld(), Bounds.GetCenter(), Bounds.GetExtent(),
				FColor::Green, true, -1.0f, 0, 3.0f);
		}
	}
#endif
}

void AADMissionTriggerVolume::EndPlay(EEndPlayReason::Type EndPlayReason)
{
	OnActorBeginOverlap.RemoveDynamic(this, &AADMissionTriggerVolume::HandleBeginOverlap);
	Super::EndPlay(EndPlayReason);
}

void AADMissionTriggerVolume::HandleBeginOverlap(AActor* /*OverlappedActor*/, AActor* OtherActor)
{
	if (!bStartOnPlayerEnter || bHasTriggered || !IsValid(MissionDefinition))
	{
		return;
	}
	const APawn* OtherPawn = Cast<APawn>(OtherActor);
	if (!OtherPawn || !OtherPawn->IsPlayerControlled())
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const float Now = World->GetTimeSeconds();
	if (Now - LastAttemptWorldTime < CooldownSeconds)
	{
		return;
	}
	LastAttemptWorldTime = Now;

	AADMissionManager* Manager = AADMissionManager::Get(World);
	if (!Manager)
	{
		UE_LOG(LogApexDrive, Warning, TEXT("Mission trigger %s: no mission manager in level."),
			*GetName());
		return;
	}
	if (Manager->StartMission(MissionDefinition->MissionID) && bTriggerOnce)
	{
		bHasTriggered = true;
	}
}
