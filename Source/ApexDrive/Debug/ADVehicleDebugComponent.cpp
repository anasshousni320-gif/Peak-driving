// ADVehicleDebugComponent.cpp - Implementation of UADVehicleDebugComponent.
// Location: Source/ApexDrive/Debug/ADVehicleDebugComponent.cpp
#include "Debug/ADVehicleDebugComponent.h"

#include "ApexDrive.h" // LogApexDrive
#include "Core/ADDeveloperSettings.h"
#include "Vehicles/ADVehicle.h"
#include "Vehicles/ADVehicleTelemetryComponent.h"
#include "Vehicles/ADVehicleHandlingComponent.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "DrawDebugHelpers.h"
#include "ChaosWheeledVehicleMovementComponent.h" // FWheelStatus (suspension + contact data)

namespace
{
	constexpr float CM_PER_S_TO_KMH = 0.036f;

	/** On-screen message keys (spaced so the pawn's HUD line never collides). */
	constexpr uint32 TELEMETRY_BLOCK_KEY = 4001;
	constexpr uint32 RUN_BLOCK_KEY = 4010;
}

UADVehicleDebugComponent::UADVehicleDebugComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// Inert unless Configure() finds overlays enabled in a dev build.
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UADVehicleDebugComponent::Configure(AADVehicle* InVehicle)
{
	OwnerVehicle = InVehicle;

#if !UE_BUILD_SHIPPING
	const UADDeveloperSettings* Settings = GetDefault<UADDeveloperSettings>();
	const bool bActive = (InVehicle != nullptr) && Settings && Settings->bShowDebugOverlays;
#else
	const bool bActive = false;	// shipping: never
#endif

	Telemetry = InVehicle ? InVehicle->GetVehicleTelemetryComponent() : nullptr;
	Handling = InVehicle ? InVehicle->GetVehicleHandlingComponent() : nullptr;

	PrimaryComponentTick.SetTickFunctionEnable(bActive);

#if !UE_BUILD_SHIPPING
	if (bActive)
	{
		UE_LOG(LogApexDrive, Log, TEXT("Vehicle debug component active on %s (T = run timer)."), *InVehicle->GetName());
	}
#endif
}

void UADVehicleDebugComponent::BeginPlay()
{
	Super::BeginPlay();
	// Pawn enables us in Configure; nothing else needed here.
}

void UADVehicleDebugComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const AADVehicle* Vehicle = OwnerVehicle.Get();
	if (!Vehicle || !Telemetry.IsValid())
	{
		return;
	}

	const FADVehicleTelemetrySnapshot Snapshot = Telemetry->GetSnapshot();

#if !UE_BUILD_SHIPPING
	DrawVisualizers(Snapshot);
	if (bDrawTelemetryBlock)
	{
		DrawTelemetryBlock(Snapshot);
	}
	UpdateRunTiming(Snapshot, DeltaTime);
#endif
}

//~ Visualizers -------------------------------------------------------------------

void UADVehicleDebugComponent::DrawVisualizers(const FADVehicleTelemetrySnapshot& Snapshot)
{
	const AADVehicle* Vehicle = OwnerVehicle.Get();
	UWorld* World = GetWorld();
	if (!Vehicle || !World)
	{
		return;
	}

	UChaosWheeledVehicleMovementComponent* Wheeled = Vehicle->GetWheeledMovementComponent();
	if (!Wheeled)
	{
		return;
	}

	const FTransform VehicleTransform = Vehicle->GetActorTransform();
	const int32 NumWheels = Wheeled->GetNumWheels();

	for (int32 Index = 0; Index < NumWheels; ++Index)
	{
		const FWheelStatus Status = Wheeled->GetWheelState(Index);
		if (!Status.bContact)
		{
			continue;
		}

		// Contact point (world space from the Chaos wheel state).
		const FVector ContactPoint = Status.ContactPoint;

		if (bDrawWheelContacts)
		{
			// Color by classified surface (Area F verification aid).
			const EADSurfaceType Surface = UADSurfaceTypeLibrary::GetSurfaceType(Status.PhysMaterial.Get());
			::DrawDebugSolidBox(World, ContactPoint, FVector(6.0f, 6.0f, 2.0f), GetSurfaceColor(Surface), false, -1.0f, SDPG_World);
		}

		if (bDrawSlipIndicators)
		{
			// Green = gripping, yellow = slipping, red = skidding.
			FColor GripColor = FColor::Green;
			if (Status.SkidMagnitude > 0.3f)
			{
				GripColor = FColor::Red;
			}
			else if (Status.bIsSlipping || Status.SlipMagnitude > 0.3f)
			{
				GripColor = FColor::Yellow;
			}
			::DrawDebugLine(World, ContactPoint, ContactPoint + FVector(0.0f, 0.0f, 25.0f + 75.0f * Status.SlipMagnitude), GripColor, false, -1.0f, SDPG_World, 3.0f);
		}

		if (bDrawSuspensionTravel)
		{
			// Normalized travel bar above the contact point (compression fraction).
			const float NormalizedTravel = FMath::Clamp(Status.NormalizedSuspensionLength, 0.0f, 1.0f);
			const FVector Base = ContactPoint + FVector(0.0f, 0.0f, 40.0f);
			::DrawDebugLine(World, Base, Base + FVector(0.0f, 0.0f, 40.0f), FColor(60, 60, 60), false, -1.0f, SDPG_World, 2.0f);
			::DrawDebugLine(World, Base, Base + FVector(0.0f, 0.0f, 40.0f * NormalizedTravel), FColor::Orange, false, -1.0f, SDPG_World, 2.0f);
		}
	}
}

//~ Telemetry block ----------------------------------------------------------------

const TCHAR* UADVehicleDebugComponent::GetSurfaceName(EADSurfaceType SurfaceType)
{
	switch (SurfaceType)
	{
	case EADSurfaceType::Asphalt:	 return TEXT("Asphalt");
	case EADSurfaceType::WetAsphalt: return TEXT("Wet");
	case EADSurfaceType::Gravel:	 return TEXT("Gravel");
	case EADSurfaceType::LowGrip:	 return TEXT("LowGrip");
	default:						 return TEXT("Unknown");
	}
}

FColor UADVehicleDebugComponent::GetSurfaceColor(EADSurfaceType SurfaceType)
{
	switch (SurfaceType)
	{
	case EADSurfaceType::Asphalt:	 return FColor::Silver;
	case EADSurfaceType::WetAsphalt: return FColor::Blue;
	case EADSurfaceType::Gravel:	 return FColor(139, 106, 62);	// brown
	case EADSurfaceType::LowGrip:	 return FColor::Cyan;
	default:						 return FColor::Magenta;
	}
}

void UADVehicleDebugComponent::DrawTelemetryBlock(const FADVehicleTelemetrySnapshot& S)
{
	if (!GEngine)
	{
		return;
	}

	const uint32 Key = TELEMETRY_BLOCK_KEY;
	GEngine->AddOnScreenDebugMessage(Key, -1.0f, FColor::White, FString::Printf(
		TEXT("TELEMETRY  |  spd %.0f km/h (fwd %.0f)  |  gear %d  rpm %.0f"),
		S.SpeedKMH, S.ForwardSpeedKMH, S.Gear, S.EngineRPM));
	GEngine->AddOnScreenDebugMessage(Key + 1, -1.0f, FColor::White, FString::Printf(
		TEXT("G forces   |  long %+.2f  lat %+.2f  |  slip %.2f  skid %.2f"),
		S.LongitudinalG, S.LateralG, S.MaxDrivenWheelSlip, S.MaxWheelSkid));
	GEngine->AddOnScreenDebugMessage(Key + 2, -1.0f, FColor::White, FString::Printf(
		TEXT("Assists    |  TC %.2f  ABS %.2f  ESC %.2f  |  surface %s  |  %.1f ms"),
		S.TractionControlIntervention, S.ABSIntervention, S.StabilityIntervention,
		GetSurfaceName(S.GroundSurface), S.FrameTimeMs));
}

//~ Run timing -----------------------------------------------------------------------

void UADVehicleDebugComponent::StartRun()
{
	bRunActive = true;
	RunElapsedSeconds = 0.0f;
	RunDistanceCm = 0.0f;
	BrakingDistanceCm = -1.0f;
	ZeroTo100KMHTime = -1.0f;
	MaxSpeedKMH = 0.0f;
	PeakLateralG = 0.0f;
	PeakLongitudinalG = 0.0f;
	bPassed100KMH = false;

	UE_LOG(LogApexDrive, Log, TEXT("Track run started."));

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(RUN_BLOCK_KEY, 2.0f, FColor::Yellow, TEXT("RUN: measuring..."));
	}
}

void UADVehicleDebugComponent::UpdateRunTiming(const FADVehicleTelemetrySnapshot& S, float DeltaTime)
{
	if (!bRunActive)
	{
		return;
	}

	RunElapsedSeconds += DeltaTime;
	MaxSpeedKMH = FMath::Max(MaxSpeedKMH, S.SpeedKMH);
	PeakLateralG = FMath::Max(PeakLateralG, FMath::Abs(S.LateralG));
	PeakLongitudinalG = FMath::Max(PeakLongitudinalG, FMath::Abs(S.LongitudinalG));

	const bool bBraking = S.Brake > 0.3f;

	// Distance accounting splits into pre-brake and braking phases: the
	// braking distance is measured from the 100 km/h crossing point (or from
	// brake application if 100 km/h was not reached).
	if (bBraking && BrakingDistanceCm < 0.0f)
	{
		BrakingDistanceCm = 0.0f;	// start measuring
	}
	if (BrakingDistanceCm >= 0.0f)
	{
		BrakingDistanceCm += S.SpeedKMH / CM_PER_S_TO_KMH * DeltaTime;
	}
	else
	{
		RunDistanceCm += S.SpeedKMH / CM_PER_S_TO_KMH * DeltaTime;
	}

	// 0-100 km/h: clock starts at first movement, stops at the crossing.
	if (!bPassed100KMH && S.SpeedKMH >= 100.0f)
	{
		bPassed100KMH = true;
		ZeroTo100KMHTime = RunElapsedSeconds;
	}

	// Braking completes when the vehicle stops after having braked.
	if (BrakingDistanceCm >= 0.0f && S.SpeedKMH <= 0.5f)
	{
		EndRun();
	}
}

void UADVehicleDebugComponent::EndRun()
{
	if (!bRunActive)
	{
		return;
	}
	bRunActive = false;

	FADTrackRunResult Result;
	Result.bCompleted = true;
	Result.MaxSpeedKMH = MaxSpeedKMH;
	Result.ZeroTo100KMHTime = bPassed100KMH ? ZeroTo100KMHTime : -1.0f;
	Result.BrakingDistanceCm = BrakingDistanceCm;
	Result.PeakLateralG = PeakLateralG;
	Result.PeakLongitudinalG = PeakLongitudinalG;
	Result.DurationSeconds = RunElapsedSeconds;
	Result.TotalDistanceCm = RunDistanceCm;
	LastRunResult = Result;

	UE_LOG(LogApexDrive, Log, TEXT("Track run: 0-100 %s | braking %s | max %.0f km/h | peak G (lat %.2f, long %.2f) | %.1f s"),
		Result.ZeroTo100KMHTime > 0.0f ? *FString::Printf(TEXT("%.2f s"), Result.ZeroTo100KMHTime) : TEXT("n/a"),
		Result.BrakingDistanceCm > 0.0f ? *FString::Printf(TEXT("%.0f cm"), Result.BrakingDistanceCm) : TEXT("n/a"),
		Result.MaxSpeedKMH, Result.PeakLateralG, Result.PeakLongitudinalG, Result.DurationSeconds);

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(RUN_BLOCK_KEY, 5.0f, FColor::Green, FString::Printf(
			TEXT("RUN DONE  |  0-100: %s  |  brake: %s  |  max %.0f km/h"),
			Result.ZeroTo100KMHTime > 0.0f ? *FString::Printf(TEXT("%.2f s"), Result.ZeroTo100KMHTime) : TEXT("n/a"),
			Result.BrakingDistanceCm > 0.0f ? *FString::Printf(TEXT("%.0f cm"), Result.BrakingDistanceCm) : TEXT("n/a"),
			Result.MaxSpeedKMH));
	}

	OnRunCompleted.Broadcast(Result);
}
