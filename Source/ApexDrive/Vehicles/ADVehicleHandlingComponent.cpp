// ADVehicleHandlingComponent.cpp - Implementation of UADVehicleHandlingComponent.
// Location: Source/ApexDrive/Vehicles/ADVehicleHandlingComponent.cpp
#include "Vehicles/ADVehicleHandlingComponent.h"

#include "ApexDrive.h" // LogApexDrive
#include "Vehicles/ADVehicleDataAsset.h"
#include "ChaosWheeledVehicleMovementComponent.h" // also provides FWheelStatus (GetWheelState's return type)
#include "GameFramework/Pawn.h"
#include "Components/PrimitiveComponent.h"

namespace
{
	constexpr float CM_PER_S_TO_KMH = 0.036f;

	/** Curvature of the speed-sensitive steering curve (Part 5): 1 = linear falloff. */
	float SteeringAvailabilityFraction(float ForwardSpeedKMH, float LowSpeedKMH, float HighSpeedKMH, float HighSpeedFraction)
	{
		if (ForwardSpeedKMH <= LowSpeedKMH)
		{
			return 1.0f;	// parking lot: full steering angle available
		}
		if (ForwardSpeedKMH >= HighSpeedKMH)
		{
			return HighSpeedFraction;
		}

		// Smooth interpolation between the anchors (smoothstep on the segment).
		const float Alpha = (ForwardSpeedKMH - LowSpeedKMH) / FMath::Max(HighSpeedKMH - LowSpeedKMH, 1.0f);
		const float Smooth = Alpha * Alpha * (3.0f - 2.0f * Alpha);
		return FMath::Lerp(1.0f, HighSpeedFraction, Smooth);
	}
}

UADVehicleHandlingComponent::UADVehicleHandlingComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;	// AADVehicle enables tick after Configure
}

void UADVehicleHandlingComponent::Configure(UADVehicleDataAsset* InVehicleData, UChaosWheeledVehicleMovementComponent* InMovement)
{
	VehicleData = InVehicleData;
	Movement = InMovement;
	PrimaryComponentTick.SetTickFunctionEnable(InMovement != nullptr);

	if (VehicleData)
	{
		VehicleData->EnsureDefaultGears();
	}
}

float UADVehicleHandlingComponent::ComputeSteering(float RawSteering, float DeltaTime, float ForwardSpeedCMs)
{
	const float ForwardKMH = ForwardSpeedCMs * CM_PER_S_TO_KMH;

	float Availability = 1.0f;
	float ResponseSpeed = 4.0f;
	float ReturnSpeed = 7.0f;
	if (VehicleData)
	{
		Availability = SteeringAvailabilityFraction(
			ForwardKMH,
			VehicleData->SteeringCurveLowSpeedKMH,
			VehicleData->SteeringCurveHighSpeedKMH,
			VehicleData->SteeringCurveHighSpeedFraction);
		ResponseSpeed = VehicleData->SteeringResponseSpeed;
		ReturnSpeed = VehicleData->SteeringReturnSpeed;
	}

	// Stat modifiers: steering upgrades widen availability and quicken rates.
	Availability = FMath::Clamp(Availability * StatModifiers.SteeringMult, 0.0f, 1.0f);
	ResponseSpeed = FMath::Max(ResponseSpeed * StatModifiers.SteeringMult, 0.1f);
	ReturnSpeed = FMath::Max(ReturnSpeed * StatModifiers.SteeringMult, 0.1f);

	// Target: raw input, but scaled by how much steering the speed allows.
	const float Target = RawSteering * Availability;

	// Return-to-center releases the interp toward zero at the faster rate.
	const float InterpSpeed = (FMath::Abs(RawSteering) > KINDA_SMALL_NUMBER) ? ResponseSpeed : ReturnSpeed;
	SmoothedSteering = FMath::FInterpTo(SmoothedSteering, Target, DeltaTime, InterpSpeed);
	return FMath::Clamp(SmoothedSteering, -1.0f, 1.0f);
}

void UADVehicleHandlingComponent::SetPropulsionInputs(float InSmoothedThrottle, float InSmoothedBrake)
{
	SmoothedThrottle = InSmoothedThrottle;
	SmoothedBrake = InSmoothedBrake;
}

float UADVehicleHandlingComponent::ApplyTractionControl(float InSmoothedThrottle, float DeltaTime)
{
	Debug.TractionControlIntervention = 0.0f;

	if (!VehicleData || !VehicleData->bTractionControlEnabled || !Movement.IsValid())
	{
		return InSmoothedThrottle;
	}

	// Driven-wheel slip -> clamp how much throttle reaches Chaos this frame.
	if (Debug.MaxDrivenWheelSlip > VehicleData->TractionControlSlipThreshold)
	{
		const float Overshoot = Debug.MaxDrivenWheelSlip - VehicleData->TractionControlSlipThreshold;
		Debug.TractionControlIntervention = FMath::Clamp(Overshoot * VehicleData->TractionControlStrength * StatModifiers.GripMult * 4.0f, 0.0f, 1.0f);
	}

	return InSmoothedThrottle * (1.0f - Debug.TractionControlIntervention);
}

float UADVehicleHandlingComponent::ApplyABS(float InSmoothedBrake, float DeltaTime)
{
	Debug.ABSIntervention = 0.0f;

	if (!VehicleData || !VehicleData->bABSEnabled || !Movement.IsValid())
	{
		return InSmoothedBrake;
	}

	// Skidding wheels under braking -> bleed brake input toward the edge of grip.
	if (Debug.MaxWheelSkid > KINDA_SMALL_NUMBER)
	{
		Debug.ABSIntervention = FMath::Clamp(Debug.MaxWheelSkid * VehicleData->ABSStrength * StatModifiers.GripMult, 0.0f, 1.0f);
	}

	return InSmoothedBrake * (1.0f - Debug.ABSIntervention);
}

float UADVehicleHandlingComponent::ApplyStabilityAssist(float DeltaTime)
{
	Debug.StabilityIntervention = 0.0f;

	if (!VehicleData || !VehicleData->bStabilityAssistEnabled || !Movement.IsValid())
	{
		return 0.0f;
	}

	const float YawRate = GetYawRateMagnitude();
	if (YawRate <= VehicleData->StabilityYawRateThreshold)
	{
		return 0.0f;
	}

	// Opposite steering input against the yaw, scaled by overshoot * strength.
	const float Overshoot = YawRate - VehicleData->StabilityYawRateThreshold;
	Debug.StabilityIntervention = FMath::Clamp(Overshoot * VehicleData->StabilityAssistStrength * StatModifiers.GripMult, 0.0f, 1.0f);

	// Counter-steer direction: sign of the yaw (angular velocity around world
	// up), read from the root primitive (pawns have no angular velocity API).
	const AActor* Owner = GetOwner();
	const UPrimitiveComponent* RootPrim = Owner ? Cast<UPrimitiveComponent>(Owner->GetRootComponent()) : nullptr;
	if (!RootPrim)
	{
		return 0.0f;
	}
	const FVector AngularVelocityRad = RootPrim->GetPhysicsAngularVelocityInRadians();
	const float YawSign = FMath::Sign(FVector::DotProduct(AngularVelocityRad, FVector::UpVector));
	return -YawSign * Debug.StabilityIntervention;
}

float UADVehicleHandlingComponent::ApplySpeedLimiter(float InSmoothedThrottle) const
{
	if (!VehicleData || VehicleData->MaxSpeedKMH <= 0.0f)
	{
		return InSmoothedThrottle;
	}

	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn)
	{
		return InSmoothedThrottle;
	}

	// Top-speed upgrades raise the limiter; 0 (uncapped stock) stays uncapped.
	const float LimitKMH = VehicleData->MaxSpeedKMH * FMath::Max(StatModifiers.TopSpeedMult, 0.1f);
	const float SpeedKMH = Pawn->GetVelocity().Size() * CM_PER_S_TO_KMH;
	if (SpeedKMH < LimitKMH)
	{
		return InSmoothedThrottle;
	}

	// Hard clamp: no throttle once at the limit.
	return 0.0f;
}

bool UADVehicleHandlingComponent::ShouldBlockReverse() const
{
	if (!VehicleData)
	{
		return false;
	}
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn)
	{
		return false;
	}
	const float ForwardKMH = FMath::Abs(Pawn->GetVelocity().Size() * CM_PER_S_TO_KMH);
	return ForwardKMH > VehicleData->ReverseTransitionSpeedKMH;
}

bool UADVehicleHandlingComponent::CanTransitionToReverse() const
{
	return !ShouldBlockReverse();
}

void UADVehicleHandlingComponent::CaptureResetState()
{
	if (AActor* Owner = GetOwner())
	{
		CapturedTransform = Owner->GetActorTransform();
		bHasCapturedTransform = true;
	}
}

void UADVehicleHandlingComponent::ResetVehicleState()
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	if (bHasCapturedTransform)
	{
		// Preserve the spawn location; restore upright orientation with a
		// slight lift so wheels regain contact instead of spawning inside
		// the ground.
		FTransform ResetTransform = CapturedTransform;
		ResetTransform.AddToTranslation(FVector(0.0f, 0.0f, 50.0f));
		Owner->SetActorTransform(ResetTransform, false, /*SweepResult*/ nullptr, ETeleportType::ResetPhysics);
	}

	if (UPrimitiveComponent* RootPrim = Cast<UPrimitiveComponent>(Owner->GetRootComponent()))
	{
		RootPrim->SetPhysicsLinearVelocity(FVector::ZeroVector);
		RootPrim->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
	}

	if (Movement.IsValid())
	{
		Movement->SetThrottleInput(0.0f);
		Movement->SetBrakeInput(0.0f);
		Movement->SetSteeringInput(0.0f);
		Movement->SetHandbrakeInput(false);
		Movement->ResetVehicleState();
	}

	SmoothedThrottle = SmoothedBrake = SmoothedSteering = 0.0f;
	Debug = FHandlingDebug();
}

void UADVehicleHandlingComponent::ResetHandlingState()
{
	// State-only reset: no transform change, no Chaos ResetVehicleState call.
	SmoothedThrottle = SmoothedBrake = SmoothedSteering = 0.0f;
	Debug = FHandlingDebug();
}

float UADVehicleHandlingComponent::GetYawRateMagnitude() const
{
	const AActor* Owner = GetOwner();
	const UPrimitiveComponent* RootPrim = Owner ? Cast<UPrimitiveComponent>(Owner->GetRootComponent()) : nullptr;
	if (!RootPrim)
	{
		return 0.0f;
	}
	return FMath::Abs(FVector::DotProduct(RootPrim->GetPhysicsAngularVelocityInRadians(), FVector::UpVector));
}

void UADVehicleHandlingComponent::SampleWheelState()
{
	Debug.MaxDrivenWheelSlip = 0.0f;
	Debug.MaxWheelSkid = 0.0f;
	Debug.bAnyWheelInContact = false;

	UChaosWheeledVehicleMovementComponent* MovementComp = Movement.Get();
	if (!MovementComp || !VehicleData)
	{
		return;
	}

	// Wheel index convention (BP wizard enforces it): 0,1 = front (FL,FR);
	// NumWheels-2,NumWheels-1 = rear (RL,RR).
	// FWheelStatus member names follow the documented Chaos wheel state
	// (contact / is_slipping+slip_magnitude / is_skidding+skid_magnitude).
	const int32 NumWheels = MovementComp->GetNumWheels();
	for (int32 Index = 0; Index < NumWheels; ++Index)
	{
		const FWheelStatus Status = MovementComp->GetWheelState(Index);
		Debug.bAnyWheelInContact |= Status.bContact;
		Debug.MaxWheelSkid = FMath::Max(Debug.MaxWheelSkid, Status.SkidMagnitude);

		// Traction control only cares about the driven wheels (setup-defined).
		const bool bDrivenWheel =
			(VehicleData->DriveType == EADVehicleDriveType::AllWheelDrive) ||
			(VehicleData->DriveType == EADVehicleDriveType::FrontWheelDrive && Index < 2) ||
			(VehicleData->DriveType == EADVehicleDriveType::RearWheelDrive && Index >= NumWheels - 2);

		if (bDrivenWheel && Status.bIsSlipping)
		{
			Debug.MaxDrivenWheelSlip = FMath::Max(Debug.MaxDrivenWheelSlip, Status.SlipMagnitude);
		}
	}
}
