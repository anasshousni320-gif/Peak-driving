// ADVehicleAudioComponent.cpp - Implementation of UADVehicleAudioComponent.
// Location: Source/ApexDrive/Presentation/ADVehicleAudioComponent.cpp
#include "Presentation/ADVehicleAudioComponent.h"

#include "ApexDrive.h" // LogApexDrive
#include "Presentation/ADVehicleAudioDataAsset.h"
#include "Vehicles/ADVehicleTelemetryComponent.h"
#include "Vehicles/ADVehicleInputComponent.h"
#include "Vehicles/ADVehicle.h"
#include "Vehicles/ADVehicleTypes.h"
#include "Vehicles/ADVehicleHandlingComponent.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	constexpr float CM_PER_S_TO_KMH = 0.036f;
}

UADVehicleAudioComponent::UADVehicleAudioComponent()
{
	// Telemetry modulation only - no expensive work when silent/idle.
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UADVehicleAudioComponent::Configure(UADVehicleTelemetryComponent* InTelemetry, UADVehicleInputComponent* InInput)
{
	Telemetry = InTelemetry;
	Input = InInput;
	bConfigured = (Telemetry != nullptr);

	// Create loops lazily on first BeginPlay with data present; audio starts
	// only when both data and telemetry exist.
	PrimaryComponentTick.SetTickFunctionEnable(bConfigured);
}

void UADVehicleAudioComponent::BeginPlay()
{
	Super::BeginPlay();

	if (AudioData && AudioData->EngineLoop && GetOwner())
	{
		EngineLoopComponent = NewObject<UAudioComponent>(GetOwner());
		EngineLoopComponent->SetSound(AudioData->EngineLoop);
		EngineLoopComponent->bAutoActivate = false;
		EngineLoopComponent->SetupAttachment(GetOwner()->GetRootComponent());
		EngineLoopComponent->RegisterComponent();
		EngineLoopComponent->Play();

		UE_LOG(LogApexDrive, Log, TEXT("Vehicle audio: engine loop started on %s."), *GetOwner()->GetName());
	}

	if (AudioData && AudioData->WindLoop && GetOwner())
	{
		WindLoopComponent = NewObject<UAudioComponent>(GetOwner());
		WindLoopComponent->SetSound(AudioData->WindLoop);
		WindLoopComponent->bAutoActivate = false;
		WindLoopComponent->SetupAttachment(GetOwner()->GetRootComponent());
		WindLoopComponent->RegisterComponent();
		WindLoopComponent->Play();
	}
}

void UADVehicleAudioComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopLoops();
	Super::EndPlay(EndPlayReason);
}

void UADVehicleAudioComponent::StopLoops()
{
	if (EngineLoopComponent)
	{
		EngineLoopComponent->Stop();
		EngineLoopComponent->DestroyComponent();
		EngineLoopComponent = nullptr;
	}
	if (WindLoopComponent)
	{
		WindLoopComponent->Stop();
		WindLoopComponent->DestroyComponent();
		WindLoopComponent = nullptr;
	}
}

void UADVehicleAudioComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bConfigured || !Telemetry || !GetOwner())
	{
		return;
	}

	// Decrement cooldowns.
	GearShotCooldown = FMath::Max(0.0f, GearShotCooldown - DeltaTime);
	HornShotCooldown = FMath::Max(0.0f, HornShotCooldown - DeltaTime);
	SlipShotCooldown = FMath::Max(0.0f, SlipShotCooldown - DeltaTime);
	BrakeShotCooldown = FMath::Max(0.0f, BrakeShotCooldown - DeltaTime);

	// Owner + current input (component may run before input binds).
	AADVehicle* Vehicle = Cast<AADVehicle>(GetOwner());
	FADVehicleInputState DefaultInput;
	const FADVehicleInputState& CurrentInput = Input ? Input->GetCurrentInput() : DefaultInput;

	// --- Engine loop: pitch/volume from RPM + throttle ------------------------
	const float RPM = Vehicle ? Vehicle->GetEngineRPM() : 0.0f;
	const float RPMFraction = (AudioData && AudioData->EnginePitchMaxRPM > 0.0f)
		? FMath::Clamp(RPM / AudioData->EnginePitchMaxRPM, 0.0f, 1.0f)
		: 0.0f;
	const float TargetEngineIntensity = FMath::Clamp(RPMFraction * 0.7f + CurrentInput.Throttle * 0.3f, 0.0f, 1.0f);
	EngineIntensity = FMath::FInterpTo(EngineIntensity, TargetEngineIntensity, DeltaTime, 6.0f);

	if (EngineLoopComponent)
	{
		const float MinPitch = AudioData ? AudioData->EngineMinPitch : 0.7f;
		const float MaxPitch = AudioData ? AudioData->EngineMaxPitch : 1.7f;
		EngineLoopComponent->SetPitchMultiplier(FMath::Lerp(MinPitch, MaxPitch, RPMFraction));
		EngineLoopComponent->SetVolumeMultiplier(AudioData ? AudioData->MasterVolume * (0.35f + 0.65f * EngineIntensity) : 0.0f);
	}

	// --- Wind loop: volume from speed -------------------------------------------
	const float SpeedKMH = Telemetry->GetSpeedKMH();
	const float WindFullSpeed = AudioData ? AudioData->WindFullVolumeSpeedKMH : 140.0f;
	WindIntensity = FMath::Clamp(SpeedKMH / FMath::Max(WindFullSpeed, 1.0f), 0.0f, 1.0f);
	if (WindLoopComponent)
	{
		WindLoopComponent->SetVolumeMultiplier(AudioData ? AudioData->MasterVolume * WindIntensity : 0.0f);
	}

	// --- Slip one-shot: telemetry slip crosses the threshold --------------------
	float MaxSlip = 0.0f;
	if (Vehicle)
	{
		if (const UADVehicleHandlingComponent* Handling = Vehicle->GetVehicleHandlingComponent())
		{
			MaxSlip = Handling->GetDebugSnapshot().MaxDrivenWheelSlip;
		}
	}
	SlipIntensity = FMath::FInterpTo(SlipIntensity, FMath::Clamp(MaxSlip, 0.0f, 1.0f), DeltaTime, 8.0f);
	if (MaxSlip >= (AudioData ? AudioData->SlipTriggerThreshold : 0.3f) && SlipShotCooldown <= 0.0f)
	{
		PlayOneShot(AudioData ? AudioData->TireSlipSound : nullptr, SlipShotCooldown);
	}

	// --- Brake one-shot: rising edge of brake input -------------------------------
	if (CurrentInput.Brake > 0.2f && !bBrakeShotActive)
	{
		PlayOneShot(AudioData ? AudioData->BrakeSound : nullptr, BrakeShotCooldown);
		bBrakeShotActive = true;
	}
	else if (CurrentInput.Brake <= 0.1f)
	{
		bBrakeShotActive = false;
	}

	// --- Handbrake one-shot: rising edge of the handbrake input ----------------
	if (CurrentInput.bHandbrake && !bHandbrakeActive)
	{
		PlayHandbrake();
	}
	bHandbrakeActive = CurrentInput.bHandbrake;

	// --- Horn: rising edge of the horn input -----------------------------------
	if (CurrentInput.bHorn && !bHornActive)
	{
		PlayHorn();
	}
	bHornActive = CurrentInput.bHorn;
}

void UADVehicleAudioComponent::PlayCollision(float ImpactStrength)
{
	// Louder for harder impacts, with a global cooldown via GenericShot.
	PlayOneShot(AudioData ? AudioData->CollisionSound : nullptr, GenericShotCooldown);
}

void UADVehicleAudioComponent::PlayOneShot(USoundBase* Sound, float& CooldownRef)
{
	if (!Sound || CooldownRef > 0.0f || !GetOwner())
	{
		return;
	}
	UGameplayStatics::PlaySoundAtLocation(this, Sound, GetOwner()->GetActorLocation());
	CooldownRef = AudioData ? AudioData->OneShotCooldown : 0.5f;
}
