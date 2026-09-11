// ADVehicleTelemetryComponent.cpp - Implementation of UADVehicleTelemetryComponent.
// Location: Source/ApexDrive/Vehicles/ADVehicleTelemetryComponent.cpp
#include "Vehicles/ADVehicleTelemetryComponent.h"

#include "ApexDrive.h" // LogApexDrive
#include "Vehicles/ADVehicle.h"
#include "Vehicles/ADVehicleInputComponent.h"
#include "Vehicles/ADVehicleHandlingComponent.h"
#include "ChaosWheeledVehicleMovementComponent.h" // GetWheelState + FWheelStatus
#include "PhysicalMaterials/PhysicalMaterial.h"

namespace
{
	constexpr float CM_PER_S_TO_KMH = 0.036f;
	constexpr float CM_PER_S2_TO_G = 0.0010197162f; // 1 cm/s^2 = 1/981 G (Earth g = 981 cm/s^2)

	/** Majority vote: most common non-Unknown surface across contacting wheels. */
	EADSurfaceType MajoritySurface(const TArray<EADSurfaceType>& WheelSurfaces)
	{
		int32 Counts[4] = { 0, 0, 0, 0 };	// Asphalt, WetAsphalt, Gravel, LowGrip
		int32 Best = -1;
		int32 BestCount = 0;
		for (EADSurfaceType Surface : WheelSurfaces)
		{
			const int32 Index = static_cast<int32>(Surface) - 1;	// skip Unknown
			if (Index < 0 || Index >= 4)
			{
				continue;
			}
			++Counts[Index];
			if (Counts[Index] > BestCount)
			{
				BestCount = Counts[Index];
				Best = Index;
			}
		}
		return (Best >= 0) ? static_cast<EADSurfaceType>(Best + 1) : EADSurfaceType::Unknown;
	}
}

UADVehicleTelemetryComponent::UADVehicleTelemetryComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// Telemetry ticks only when a vehicle provides it; the pawn enables the
	// tick in BeginPlay (mirrors the handling component's pattern).
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UADVehicleTelemetryComponent::BeginPlay()
{
	Super::BeginPlay();

	OwnerVehicle = Cast<AADVehicle>(GetOwner());
	if (!OwnerVehicle.IsValid())
	{
		UE_LOG(LogApexDrive, Warning, TEXT("Telemetry component on %s has no AADVehicle owner; it will not update."), *GetNameSafe(GetOwner()));
		return;
	}

	PrimaryComponentTick.SetTickFunctionEnable(true);
}

void UADVehicleTelemetryComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AADVehicle* Vehicle = OwnerVehicle.Get();
	if (!Vehicle)
	{
		return;
	}

	// --- Velocity / acceleration ------------------------------------------------
	const FVector NewVelocity = Vehicle->GetVelocity();
	const FVector NewAcceleration = (DeltaTime > KINDA_SMALL_NUMBER)
		? (NewVelocity - Velocity) / DeltaTime
		: FVector::ZeroVector;
	Acceleration = FMath::VInterpTo(Acceleration, NewAcceleration, DeltaTime, AccelerationSmoothing);
	Velocity = NewVelocity;

	// Project world acceleration into the vehicle plane (excludes gravity).
	const FTransform VehicleTransform = Vehicle->GetActorTransform();
	const FVector LocalAcceleration = VehicleTransform.InverseTransformVectorNoScale(Acceleration);
	LongitudinalG = LocalAcceleration.X * CM_PER_S2_TO_G;
	LateralG = LocalAcceleration.Y * CM_PER_S2_TO_G;

	bIsMoving = Velocity.Size() > MovingThreshold;
	FrameTimeMs = FMath::Clamp(DeltaTime * 1000.0f, 0.0f, 1000.0f);

	// --- Ground surface (per-wheel PhysMaterial -> majority vote) ----------------
	UChaosWheeledVehicleMovementComponent* Wheeled = Vehicle->GetWheeledMovementComponent();
	if (Wheeled)
	{
		const int32 NumWheels = Wheeled->GetNumWheels();
		TArray<EADSurfaceType> WheelSurfaces;
		WheelSurfaces.Reserve(NumWheels);
		for (int32 Index = 0; Index < NumWheels; ++Index)
		{
			const FWheelStatus Status = Wheeled->GetWheelState(Index);
			if (Status.bContact)
			{
				WheelSurfaces.Add(UADSurfaceTypeLibrary::GetSurfaceType(Status.PhysMaterial.Get()));
			}
		}
		GroundSurface = MajoritySurface(WheelSurfaces);
	}
	else
	{
		GroundSurface = EADSurfaceType::Unknown;
	}
}

float UADVehicleTelemetryComponent::GetSpeedKMH() const
{
	return Velocity.Size() * CM_PER_S_TO_KMH;
}

float UADVehicleTelemetryComponent::GetForwardSpeedKMH() const
{
	const AADVehicle* Vehicle = OwnerVehicle.Get();
	if (!Vehicle)
	{
		return 0.0f;
	}
	return FVector::DotProduct(Vehicle->GetActorForwardVector(), Velocity) * CM_PER_S_TO_KMH;
}

FADVehicleTelemetrySnapshot UADVehicleTelemetryComponent::GetSnapshot() const
{
	FADVehicleTelemetrySnapshot Snapshot;

	Snapshot.SpeedKMH = GetSpeedKMH();
	Snapshot.ForwardSpeedKMH = GetForwardSpeedKMH();
	Snapshot.LongitudinalG = LongitudinalG;
	Snapshot.LateralG = LateralG;
	Snapshot.GroundSurface = GroundSurface;
	Snapshot.FrameTimeMs = FrameTimeMs;

	if (const AADVehicle* Vehicle = OwnerVehicle.Get())
	{
		Snapshot.EngineRPM = Vehicle->GetEngineRPM();
		Snapshot.Gear = Vehicle->GetCurrentGear();

		if (const UADVehicleInputComponent* Input = Vehicle->GetVehicleInputComponent())
		{
			const FADVehicleInputState& Raw = Input->GetCurrentInput();
			Snapshot.Throttle = Raw.Throttle;
			Snapshot.Brake = Raw.Brake;
			Snapshot.Steering = Raw.Steering;
			Snapshot.bHandbrake = Raw.bHandbrake;
		}

		if (const UADVehicleHandlingComponent* Handling = Vehicle->GetVehicleHandlingComponent())
		{
			const UADVehicleHandlingComponent::FHandlingDebug& HDebug = Handling->GetDebugSnapshot();
			Snapshot.MaxDrivenWheelSlip = HDebug.MaxDrivenWheelSlip;
			Snapshot.MaxWheelSkid = HDebug.MaxWheelSkid;
			Snapshot.bAnyWheelInContact = HDebug.bAnyWheelInContact;
			Snapshot.TractionControlIntervention = HDebug.TractionControlIntervention;
			Snapshot.ABSIntervention = HDebug.ABSIntervention;
			Snapshot.StabilityIntervention = HDebug.StabilityIntervention;
		}
	}

	return Snapshot;
}
