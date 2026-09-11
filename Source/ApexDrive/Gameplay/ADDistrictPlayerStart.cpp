// ADDistrictPlayerStart.cpp - Implementation of ADDistrictPlayerStart.
// Location: Source/ApexDrive/Gameplay/ADDistrictPlayerStart.cpp
#include "Gameplay/ADDistrictPlayerStart.h"

#include "ApexDrive.h" // LogApexDrive
#include "Core/ADDeveloperSettings.h"
#include "Core/ADPlayerController.h"
#include "Vehicles/ADVehicle.h"

#include "DrawDebugHelpers.h"
#include "Engine/Utils.h" // TActorIterator
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

namespace
{
	/** Retry cadence for the controller-ready hand-off loop. */
	constexpr float IntroduceRetryIntervalSeconds = 0.25f;

	/** Hand-off attempts before giving up (12 x 0.25 s = 3 s budget). */
	constexpr int32 MaxIntroduceRetries = 12;
}

ADDistrictPlayerStart::ADDistrictPlayerStart()
{
	PrimaryActorTick.bCanEverTick = true;
	// Tick stays off unless the district debug view is actually enabled
	// (BeginPlay); default level placement must not tick.
	PrimaryActorTick.bStartWithTickEnabled = false;
}

void ADDistrictPlayerStart::BeginPlay()
{
	Super::BeginPlay();

	// Single-instance guard: two placed starts would both spawn vehicles and
	// fight over possession. Deterministic: the higher UniqueID self-disables
	// (level actors all exist before any BeginPlay runs, so both see each
	// other regardless of BeginPlay order).
	for (TActorIterator<ADDistrictPlayerStart> It(GetWorld()); It; ++It)
	{
		if (*It != this && (*It)->GetUniqueID() < GetUniqueID())
		{
			UE_LOG(LogApexDrive, Warning, TEXT("DistrictPlayerStart %s: duplicate of %s - this instance stays inert."),
				*GetName(), *(*It)->GetName());
			return;
		}
	}

#if !UE_BUILD_SHIPPING
	if (const UADDeveloperSettings* Settings = GetDefault<UADDeveloperSettings>())
	{
		SetActorTickEnabled(bDrawDebug && Settings->bShowDebugOverlays);
	}
#endif

	GarageVehicle = SpawnGarageVehicle();
	if (!IsValid(GarageVehicle))
	{
		UE_LOG(LogApexDrive, Error,
			TEXT("DistrictPlayerStart %s: no garage vehicle (VehicleClass unset or spawn failed). "
				"Assign BP_TestVehicle (or a district BP child) on the actor."),
			*GetName());
		return;
	}

	PlaceVehicleAtPad(GarageVehicle);

	if (bAutoPossessOnStart)
	{
		TryIntroduceVehicleToPlayer();
	}
	else
	{
		FinishHandOff();
	}
}

void ADDistrictPlayerStart::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

#if !UE_BUILD_SHIPPING
	const FVector Pad = GetActorLocation();
	const FVector Exit = Pad + GetActorForwardVector().RotateAngleAxis(VehicleSpawnYawOffsetDeg, FVector::UpVector) * 400.0f;

	DrawDebugSphere(GetWorld(), Pad + FVector(0.f, 0.f, VehicleSpawnHeightCM), 120.0f, 12, FColor::Green, false, -1.0f, 0, 1.5f);
	DrawDebugDirectionalArrow(GetWorld(), Pad, Exit, 200.0f, FColor::Yellow, false, -1.0f, 0, 2.0f);
	DrawDebugString(GetWorld(), Pad + FVector(0.f, 0.f, 200.0f), TEXT("Garage spawn"), nullptr, FColor::White, 0.0f, true);

	if (IsValid(GarageVehicle))
	{
		DrawDebugLine(GetWorld(), Pad, GarageVehicle->GetActorLocation(), FColor::Green, false, -1.0f, 0, 1.0f);
	}
#endif
}

AADVehicle* ADDistrictPlayerStart::SpawnGarageVehicle()
{
	if (VehicleOverride)
	{
		return VehicleOverride;
	}

	if (!bSpawnVehicleOnStart || !VehicleClass || !GetWorld())
	{
		return nullptr;
	}

	FActorSpawnParameters Params;
	// The pad may sit flush on the garage floor mesh: nudge, never fail.
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	Params.ObjectFlags |= RF_Transient; // respawned fresh by this actor on level restart

	return GetWorld()->SpawnActor<AADVehicle>(VehicleClass, GetPadTransform(), Params);
}

FTransform ADDistrictPlayerStart::GetPadTransform() const
{
	const FQuat Yaw = FQuat(FVector::UpVector, FMath::DegreesToRadians(VehicleSpawnYawOffsetDeg));
	FTransform Transform(Yaw * GetActorQuat(), GetActorLocation() + FVector(0.f, 0.f, VehicleSpawnHeightCM));
	Transform.NormalizeRotation();
	return Transform;
}

void ADDistrictPlayerStart::PlaceVehicleAtPad(AADVehicle* Vehicle)
{
	if (!Vehicle)
	{
		return;
	}

	// Full reset primitive shared with traffic recovery: upright at the pad,
	// motion/input zeroed, forward gear engaged (ADVehicle.cpp).
	Vehicle->TrafficResetToLane(GetPadTransform());
}

void ADDistrictPlayerStart::TryIntroduceVehicleToPlayer()
{
	if (bInitialHandOffDone || !IsValid(GarageVehicle))
	{
		return;
	}

	APlayerController* FirstController = UGameplayStatics::GetPlayerController(this, 0);
	AADPlayerController* ApexController = Cast<AADPlayerController>(FirstController);

	if (!ApexController)
	{
		RequestIntroduceRetry();
		return;
	}

	// Never yank the player out of a vehicle they already drive (retry race,
	// or a manual possess that beat us to it).
	AADVehicle* AlreadyPossessed = ApexController->GetPossessedVehicle();
	if (AlreadyPossessed && AlreadyPossessed != GarageVehicle)
	{
		UE_LOG(LogApexDrive, Warning, TEXT("DistrictPlayerStart %s: player already possesses %s - auto-possess skipped."),
			*GetName(), *AlreadyPossessed->GetName());
		FinishHandOff();
		return;
	}

	if (AlreadyPossessed == GarageVehicle)
	{
		FinishHandOff();
		return;
	}

	// The GameMode spawns the engine default pawn; capture it before the
	// possess so the district never keeps two live pawns around.
	APawn* DefaultPawn = ApexController->GetPawn();

	ApexController->PossessVehicle(GarageVehicle);

	if (bDestroyDefaultPawnOnPossess && DefaultPawn && DefaultPawn != GarageVehicle &&
		!DefaultPawn->IsPendingKillPending())
	{
		DefaultPawn->Destroy();
	}

	UE_LOG(LogApexDrive, Log, TEXT("DistrictPlayerStart %s: player seated in garage vehicle %s."),
		*GetName(), *GarageVehicle->GetName());

	FinishHandOff();
}

void ADDistrictPlayerStart::FinishHandOff()
{
	if (bInitialHandOffDone)
	{
		return;
	}

	bInitialHandOffDone = true;
	GetWorldTimerManager().ClearTimer(IntroduceRetryHandle);
	OnDistrictVehicleReady.Broadcast(GarageVehicle);
}

void ADDistrictPlayerStart::RequestIntroduceRetry()
{
	if (bInitialHandOffDone || !GetWorld())
	{
		return;
	}

	++IntroduceAttempts;
	if (IntroduceAttempts > MaxIntroduceRetries)
	{
		UE_LOG(LogApexDrive, Error,
			TEXT("DistrictPlayerStart %s: no local player controller after %.1f s - "
				"possess the garage vehicle manually (PossessVehicle)."),
			*GetName(), MaxIntroduceRetries * IntroduceRetryIntervalSeconds);
		return;
	}

	GetWorldTimerManager().SetTimer(IntroduceRetryHandle, this,
		&ADDistrictPlayerStart::TryIntroduceVehicleToPlayer, IntroduceRetryIntervalSeconds, false);
}

void ADDistrictPlayerStart::ResetVehicleToGarage()
{
	if (!IsValid(GarageVehicle))
	{
		UE_LOG(LogApexDrive, Warning, TEXT("DistrictPlayerStart %s: reset requested but no garage vehicle exists."), *GetName());
		return;
	}

	PlaceVehicleAtPad(GarageVehicle);
	UE_LOG(LogApexDrive, Log, TEXT("DistrictPlayerStart %s: garage reset performed."), *GetName());
}
