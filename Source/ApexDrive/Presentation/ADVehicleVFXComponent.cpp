// ADVehicleVFXComponent.cpp - Implementation of UADVehicleVFXComponent.
// Location: Source/ApexDrive/Presentation/ADVehicleVFXComponent.cpp
#include "Presentation/ADVehicleVFXComponent.h"

#include "ApexDrive.h" // LogApexDrive
#include "Core/ADDeveloperSettings.h"
#include "Vehicles/ADVehicle.h"
#include "Vehicles/ADVehicleTypes.h"
#include "Vehicles/ADVehicleTelemetryComponent.h"
#include "Vehicles/ADVehicleInputComponent.h"
#include "Vehicles/ADVehicleHandlingComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "NiagaraFunctionLibrary.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"

namespace
{
	constexpr float SLIP_SMOKE_THRESHOLD = 0.35f;
	constexpr float BRAKE_GLOW_MAX_INTENSITY = 2500.0f;	// cd, placeholder grade
	constexpr float LIGHT_MAX_INTENSITY = 1200.0f;
}

UADVehicleVFXComponent::UADVehicleVFXComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UADVehicleVFXComponent::Configure(UADVehicleTelemetryComponent* InTelemetry, UADVehicleInputComponent* InInput)
{
	Telemetry = InTelemetry;
	Input = InInput;
	bConfigured = (Telemetry != nullptr);
	PrimaryComponentTick.SetTickFunctionEnable(bConfigured);
}

void UADVehicleVFXComponent::BeginPlay()
{
	Super::BeginPlay();
	EnsurePoolCreated();
}

void UADVehicleVFXComponent::EnsurePoolCreated()
{
	if (bPoolCreated || !GetOwner())
	{
		return;
	}
	bPoolCreated = true;

	// One smoke emitter per wheel (pooled, reused every frame via SetActive).
	for (int32 i = 0; i < MaxWheelFX; ++i)
	{
		UNiagaraComponent* Comp = NewObject<UNiagaraComponent>(GetOwner());
		if (TireSmokeSystem)
		{
			Comp->SetAsset(TireSmokeSystem);
		}
		Comp->bAutoActivate = false;
		Comp->SetupAttachment(GetOwner()->GetRootComponent());
		Comp->RegisterComponent();
		WheelSmokePool.Add(Comp);
	}

	// Dust behind the vehicle.
	if (DustSystem)
	{
		DustComponent = NewObject<UNiagaraComponent>(GetOwner());
		DustComponent->SetAsset(DustSystem);
		DustComponent->bAutoActivate = false;
		DustComponent->SetupAttachment(GetOwner()->GetRootComponent());
		DustComponent->SetRelativeLocation(FVector(-120.0f, 0.0f, 20.0f));
		DustComponent->RegisterComponent();
	}

	// Lights (placeholder-grade; real light setups come with real vehicles).
	BrakeGlowLight = NewObject<UPointLightComponent>(GetOwner());
	BrakeGlowLight->SetupAttachment(GetOwner()->GetRootComponent());
	BrakeGlowLight->SetRelativeLocation(FVector(-180.0f, 0.0f, 60.0f));
	BrakeGlowLight->SetIntensity(0.0f);
	BrakeGlowLight->RegisterComponent();

	ReverseLight = NewObject<UPointLightComponent>(GetOwner());
	ReverseLight->SetupAttachment(GetOwner()->GetRootComponent());
	ReverseLight->SetRelativeLocation(FVector(-185.0f, 0.0f, 55.0f));
	ReverseLight->SetIntensity(0.0f);
	ReverseLight->RegisterComponent();

	UE_LOG(LogApexDrive, Log, TEXT("Vehicle VFX pool created on %s (%d wheel emitters)."), *GetOwner()->GetName(), MaxWheelFX);
}

void UADVehicleVFXComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AADVehicle* Vehicle = Cast<AADVehicle>(GetOwner());
	if (!bConfigured || !Vehicle || !Telemetry)
	{
		return;
	}

	const FADVehicleInputState& Input = this->Input
		? this->Input->GetCurrentInput()
		: FADVehicleInputState();
	const float SpeedKMH = Telemetry->GetSpeedKMH();

	// --- Wheel smoke: driven-wheel slip, telemetry-driven -----------------------
	const UADVehicleHandlingComponent* Handling = Vehicle->GetVehicleHandlingComponent();
	const float DrivenSlip = Handling ? Handling->GetDebugSnapshot().MaxDrivenWheelSlip : 0.0f;
	const float SmokeTarget = (DrivenSlip > SLIP_SMOKE_THRESHOLD && SpeedKMH > 2.0f)
		? FMath::Clamp((DrivenSlip - SLIP_SMOKE_THRESHOLD) / 0.65f, 0.0f, 1.0f)
		: 0.0f;

	for (int32 i = 0; i < MaxWheelFX && i < WheelSmokePool.Num(); ++i)
	{
		UNiagaraComponent* Comp = WheelSmokePool[i];
		if (!Comp)
		{
			continue;
		}

		WheelSmokeIntensity[i] = FMath::FInterpTo(WheelSmokeIntensity[i], SmokeTarget, DeltaTime, 4.0f);

		// Wheel offsets (gray-box): FL, FR, RL, RR around the vehicle origin.
		static const FVector WheelOffsets[MaxWheelFX] = {
			FVector(120.0f, -80.0f, 10.0f), FVector(120.0f, 80.0f, 10.0f),
			FVector(-120.0f, -80.0f, 10.0f), FVector(-120.0f, 80.0f, 10.0f)
		};
		Comp->SetWorldLocation(Vehicle->GetActorTransform().TransformPosition(WheelOffsets[i]));
		Comp->SetFloatParameter(TEXT("User.Intensity"), WheelSmokeIntensity[i]);
		Comp->SetActive(WheelSmokeIntensity[i] > 0.05f);
	}

	// --- Dust: moderate off-throttle speed (placeholder rule) --------------------
	if (DustComponent)
	{
		const bool bDustOn = SpeedKMH > 25.0f && Input.Throttle < 0.2f;
		DustComponent->SetFloatParameter(TEXT("User.Intensity"), bDustOn ? 0.5f : 0.0f);
		DustComponent->SetActive(bDustOn);
	}

	// --- Lights ---------------------------------------------------------------------
	const bool bBraking = Input.Brake > 0.1f;
	if (BrakeGlowLight)
	{
		const float TargetIntensity = bBraking ? BRAKE_GLOW_MAX_INTENSITY * FMath::Clamp(Input.Brake, 0.0f, 1.0f) : 0.0f;
		BrakeGlowLight->SetIntensity(FMath::FInterpTo(BrakeGlowLight->Intensity, TargetIntensity, DeltaTime, 10.0f));
	}
	if (ReverseLight)
	{
		const bool bReversing = Vehicle->IsInReverseMode();
		ReverseLight->SetIntensity(bReversing ? LIGHT_MAX_INTENSITY : 0.0f);
	}
}

void UADVehicleVFXComponent::SpawnCollisionSparks(const FVector& Location, float ImpactStrength)
{
	if (!CollisionSparksSystem || !GetWorld())
	{
		return;
	}
	// Event-driven burst; Niagara handles its own lifetime. Pooling one-shots
	// is unnecessary at expected collision rates.
	UNiagaraFunctionLibrary::SpawnSystemAtLocation(
		GetWorld(), CollisionSparksSystem, Location, FRotator::ZeroRotator,
		FVector::OneVector, /*bAutoDestroy*/ true, /*bAutoActivate*/ true);
}

int32 UADVehicleVFXComponent::GetPooledFXCount() const
{
	return WheelSmokePool.Num() + (DustComponent ? 1 : 0);
}
