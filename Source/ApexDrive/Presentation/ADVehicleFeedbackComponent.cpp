// ADVehicleFeedbackComponent.cpp - Implementation of UADVehicleFeedbackComponent.
// Location: Source/ApexDrive/Presentation/ADVehicleFeedbackComponent.cpp
#include "Presentation/ADVehicleFeedbackComponent.h"

#include "ApexDrive.h" // LogApexDrive
#include "Core/ADDeveloperSettings.h"
#include "Vehicles/ADVehicle.h"
#include "Vehicles/ADVehicleTypes.h"
#include "Vehicles/ADVehicleTelemetryComponent.h"
#include "Vehicles/ADVehicleHandlingComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/ForceFeedbackEffect.h"

UADVehicleFeedbackComponent::UADVehicleFeedbackComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UADVehicleFeedbackComponent::Configure(UADVehicleTelemetryComponent* InTelemetry)
{
	Telemetry = InTelemetry;
	bConfigured = (Telemetry != nullptr);
	PrimaryComponentTick.SetTickFunctionEnable(bConfigured);
}

void UADVehicleFeedbackComponent::BeginPlay()
{
	Super::BeginPlay();

	if (bConfigured)
	{
		UE_LOG(LogApexDrive, Log, TEXT("Vehicle feedback component active on %s."), *GetOwner()->GetName());
	}
}

void UADVehicleFeedbackComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bConfigured || !FeedbackData || !Telemetry)
	{
		return;
	}

	// Cooldowns.
	GearPulseCooldown = FMath::Max(0.0f, GearPulseCooldown - DeltaTime);
	LandingPulseCooldown = FMath::Max(0.0f, LandingPulseCooldown - DeltaTime);
	CollisionPulseCooldown = FMath::Max(0.0f, CollisionPulseCooldown - DeltaTime);

	AADVehicle* Vehicle = Cast<AADVehicle>(GetOwner());
	if (!Vehicle)
	{
		return;
	}

	// --- Continuous intensities --------------------------------------------------
	const float RPMFraction = FMath::Clamp(Vehicle->GetEngineRPM() / FMath::Max(FeedbackData->EngineVibrationFrequency * 100.0f, 1.0f), 0.0f, 1.0f);
	EngineVibrationIntensity = FMath::FInterpTo(EngineVibrationIntensity,
		RPMFraction * FeedbackData->EngineVibrationMax, DeltaTime, FeedbackData->VibrationSmoothing);

	const float MaxSlip = Vehicle->GetVehicleHandlingComponent()
		? Vehicle->GetVehicleHandlingComponent()->GetDebugSnapshot().MaxDrivenWheelSlip
		: 0.0f;
	SlipVibrationIntensity = FMath::FInterpTo(SlipVibrationIntensity,
		MaxSlip * FeedbackData->TireSlipStrength, DeltaTime, FeedbackData->VibrationSmoothing);

	const FADVehicleInputState& Input = Vehicle->GetVehicleInputComponent()
		? Vehicle->GetVehicleInputComponent()->GetCurrentInput()
		: FADVehicleInputState();
	BrakeVibrationIntensity = FMath::FInterpTo(BrakeVibrationIntensity,
		Input.Brake * FeedbackData->BrakingStrength, DeltaTime, FeedbackData->VibrationSmoothing);

	const float Combined = FMath::Min(
		EngineVibrationIntensity + SlipVibrationIntensity + BrakeVibrationIntensity,
		FeedbackData->MaxContinuousVibration);

	// --- Continuous effect management (churn-guarded) ----------------------------
	if (ContinuousEffect)
	{
		if (APlayerController* PC = Cast<APlayerController>(Vehicle->GetController()))
		{
			const bool bVibrationAllowed = GetDefault<UADDeveloperSettings>()->bEnableControllerVibration;
			if (bVibrationAllowed && Combined > 0.01f)
			{
				if (!bContinuousActive || FMath::Abs(CurrentContinuousScale - Combined) > 0.05f)
				{
					// Adjusting a looping effect = stop + replay at the new scale.
					PC->ClientStopForceFeedback(ContinuousEffect, TEXT("ADVehicleContinuous"));
					PC->ClientPlayForceFeedback(ContinuousEffect, Combined, /*bLooping*/ true, TEXT("ADVehicleContinuous"));
					CurrentContinuousScale = Combined;
					bContinuousActive = true;
				}
			}
			else if (bContinuousActive)
			{
				PC->ClientStopForceFeedback(ContinuousEffect, TEXT("ADVehicleContinuous"));
				bContinuousActive = false;
				CurrentContinuousScale = 0.0f;
			}
		}
	}

	// --- Landing detection (airborne -> grounded with real downward speed) --------
	const UADVehicleHandlingComponent* Handling = Vehicle->GetVehicleHandlingComponent();
	const bool bGrounded = Handling && Handling->GetDebugSnapshot().bAnyWheelInContact;
	const float VerticalSpeed = Vehicle->GetVelocity().Z;
	if (!bGrounded)
	{
		bWasAirborne = true;
		LastAirborneDownSpeed = FMath::Min(VerticalSpeed, LastAirborneDownSpeed);
	}
	else if (bWasAirborne)
	{
		bWasAirborne = false;
		if (-LastAirborneDownSpeed >= FeedbackData->LandingVelocityThreshold && LandingPulseCooldown <= 0.0f)
		{
			const float Scale = FMath::Clamp(
				-LastAirborneDownSpeed / FeedbackData->LandingVelocityThreshold, 0.0f, 1.0f) * FeedbackData->LandingStrength;
			PlayPulse(Scale);
			LandingPulseCooldown = 0.5f;
		}
		LastAirborneDownSpeed = 0.0f;
	}
}

void UADVehicleFeedbackComponent::OnGearShift()
{
	if (!FeedbackData || GearPulseCooldown > 0.0f)
	{
		return;
	}
	PlayPulse(FeedbackData->GearShiftStrength);
	GearPulseCooldown = 0.25f;
}

void UADVehicleFeedbackComponent::OnImpact(float ImpactStrength)
{
	if (!FeedbackData || CollisionPulseCooldown > 0.0f)
	{
		return;
	}
	const float Scale = FMath::Clamp(
		ImpactStrength / FMath::Max(FeedbackData->CollisionImpulseFullScale, 1.0f), 0.0f, 1.0f)
		* FeedbackData->CollisionStrengthMax;
	PlayPulse(Scale);
	CollisionPulseCooldown = 0.4f;
}

void UADVehicleFeedbackComponent::OnLanding(float DownwardSpeed)
{
	if (!FeedbackData || LandingPulseCooldown > 0.0f)
	{
		return;
	}
	const float Scale = FMath::Clamp(
		DownwardSpeed / FMath::Max(FeedbackData->LandingVelocityThreshold, 1.0f), 0.0f, 1.0f)
		* FeedbackData->LandingStrength;
	PlayPulse(Scale);
	LandingPulseCooldown = 0.5f;
}

void UADVehicleFeedbackComponent::PlayPulse(float Scale)
{
	if (!bConfigured || !PulseEffect)
	{
		return;
	}
	AADVehicle* Vehicle = Cast<AADVehicle>(GetOwner());
	APlayerController* PC = Vehicle ? Cast<APlayerController>(Vehicle->GetController()) : nullptr;
	if (!PC || !GetDefault<UADDeveloperSettings>()->bEnableControllerVibration)
	{
		return;
	}
	PC->ClientPlayForceFeedback(PulseEffect, FMath::Clamp(Scale, 0.0f, 1.0f), /*bLooping*/ false, TEXT("ADVehiclePulse"));
}

void UADVehicleFeedbackComponent::PlayContinuous(float Scale)
{
	// Managed inline in TickComponent (churn guard needs the scale history);
	// kept as a single documented entry point for future devices.
	PlayPulse(Scale);
}
