// ADMissionLocationMarker.cpp - Implementation of AADMissionLocationMarker.
// Location: Source/ApexDrive/Missions/ADMissionLocationMarker.cpp
#include "Missions/ADMissionLocationMarker.h"

#include "ApexDrive.h" // LogApexDrive
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

#if !UE_BUILD_SHIPPING
#include "Core/ADDeveloperSettings.h"
#include "DrawDebugHelpers.h"
#endif

AADMissionLocationMarker::AADMissionLocationMarker()
{
	PrimaryActorTick.bCanEverTick = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("MarkerRoot"));
}

void AADMissionLocationMarker::BeginPlay()
{
	Super::BeginPlay();

	if (LocationTag.IsNone())
	{
		UE_LOG(LogApexDrive, Warning, TEXT("Mission location marker %s has an empty LocationTag; objectives cannot reference it by tag."),
			*GetName());
	}

#if !UE_BUILD_SHIPPING
	if (const UADDeveloperSettings* DevSettings = GetDefault<UADDeveloperSettings>())
	{
		if (DevSettings->bShowDebugOverlays)
		{
			DrawDebugSphere(GetWorld(), GetActorLocation(), FMath::Max(RadiusCM, 1.0f),
				24, FColor::Cyan, true, -1.0f, 0, 5.0f);
		}
	}
#endif
}

AADMissionLocationMarker* AADMissionLocationMarker::FindMarker(UWorld* World, FName Tag)
{
	if (!World || Tag.IsNone())
	{
		return nullptr;
	}
	TArray<AActor*> Markers;
	UGameplayStatics::GetAllActorsOfClass(World, AADMissionLocationMarker::StaticClass(), Markers);
	for (AActor* Marker : Markers)
	{
		if (const AADMissionLocationMarker* LocationMarker = Cast<AADMissionLocationMarker>(Marker))
		{
			if (LocationMarker->GetLocationTag() == Tag)
			{
				return const_cast<AADMissionLocationMarker*>(LocationMarker);
			}
		}
	}
	return nullptr;
}
