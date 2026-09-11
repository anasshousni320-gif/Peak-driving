// ADVehicle.cpp - Implementation of AADVehicle (Step 3).
// Location: Source/ApexDrive/Vehicles/ADVehicle.cpp
#include "Vehicles/ADVehicle.h"

#include "ApexDrive.h" // LogApexDrive
#include "Core/ADDeveloperSettings.h"
#include "Vehicles/ADVehicleDataAsset.h"
#include "Vehicles/ADVehicleInputComponent.h"
#include "Vehicles/ADVehicleTelemetryComponent.h"
#include "Vehicles/ADVehicleHandlingComponent.h"
#include "Presentation/ADVehicleCameraComponent.h"
#include "Presentation/ADVehicleAudioComponent.h"
#include "Presentation/ADVehicleVFXComponent.h"
#include "Presentation/ADVehicleFeedbackComponent.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "EnhancedInputComponent.h"
#include "DrawDebugHelpers.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"

namespace
{
	constexpr float CM_PER_S_TO_KMH = 0.036f;

	/** Draws a debug arrow only in non-shipping builds. */
	void DrawDebugArrow(const UWorld* World, const FVector& Start, const FVector& End, const FColor& Color)
	{
#if ENABLE_DRAW_DEBUG
		::DrawDebugDirectionalArrow(World, Start, End, 60.0f, Color, false, -1.0f, SDPG_World, 1.5f);
#else
		(void)World; (void)Start; (void)End; (void)Color;
#endif
	}
}

AADVehicle::AADVehicle(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// Components (created for every child, incl. BP_TestVehicle).
	VehicleInputComponent = CreateDefaultSubobject<UADVehicleInputComponent>(TEXT("VehicleInputComponent"));
	VehicleTelemetryComponent = CreateDefaultSubobject<UADVehicleTelemetryComponent>(TEXT("VehicleTelemetryComponent"));
	VehicleHandlingComponent = CreateDefaultSubobject<UADVehicleHandlingComponent>(TEXT("VehicleHandlingComponent"));

	// Presentation components (Step 4). Each is inert until its data asset is
	// assigned in the vehicle Blueprint.
	VehicleCameraComponent = CreateDefaultSubobject<UADVehicleCameraComponent>(TEXT("VehicleCameraComponent"));
	VehicleAudioComponent = CreateDefaultSubobject<UADVehicleAudioComponent>(TEXT("VehicleAudioComponent"));
	VehicleVFXComponent = CreateDefaultSubobject<UADVehicleVFXComponent>(TEXT("VehicleVFXComponent"));
	VehicleFeedbackComponent = CreateDefaultSubobject<UADVehicleFeedbackComponent>(TEXT("VehicleFeedbackComponent"));

	// Driving pawns tick every frame to run the movement pipeline.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
}

void AADVehicle::BeginPlay()
{
	Super::BeginPlay();

	// Apply the config values C++ owns to the verified Chaos members.
	if (UChaosVehicleMovementComponent* Movement = GetVehicleMovementComponent())
	{
		if (VehicleData)
		{
			Movement->Mass = FMath::Max(VehicleData->VehicleMass, 1.0f);
			Movement->CenterOfMassOverride = VehicleData->CenterOfMassOffset;
			Movement->bEnableCenterOfMassOverride = !VehicleData->CenterOfMassOffset.IsZero();
			// Engine braking as idle brake (verified Chaos member).
			Movement->IdleBrakeInput = FMath::Clamp(VehicleData->EngineBraking, 0.0f, 1.0f);
		}
	}
	else
	{
		UE_LOG(LogApexDrive, Warning, TEXT("%s has no Chaos movement component; it cannot drive."), *GetName());
	}

	if (!VehicleData)
	{
		UE_LOG(LogApexDrive, Warning, TEXT("%s has no VehicleData asset assigned; handling falls back to defaults."), *GetName());
	}

	// Handling component: data + wheeled movement access, then it ticks.
	VehicleHandlingComponent->Configure(VehicleData, GetWheeledMovementComponent());

	// Capture the spawn transform for the development reset (R).
	VehicleHandlingComponent->CaptureResetState();

	// Input-component exit relay -> pawn delegate -> controller.
	VehicleInputComponent->OnExitAction.AddDynamic(this, &AADVehicle::HandleExitAction);
	VehicleInputComponent->OnResetAction.AddDynamic(this, &AADVehicle::HandleResetAction);

	// Camera action -> camera component (V / Right Shoulder).
	VehicleInputComponent->OnCameraAction.AddDynamic(this, &AADVehicle::HandleCameraAction);

	// Look input -> camera component (Step 5 orbit; camera-only consumption).
	VehicleInputComponent->OnLookInput.AddDynamic(this, &AADVehicle::HandleLookInput);

	// Presentation wiring: each component reads telemetry/input; the pawn only
	// hands over references and relays events.
	VehicleCameraComponent->Configure(this);
	VehicleAudioComponent->Configure(VehicleTelemetryComponent, VehicleInputComponent);
	VehicleVFXComponent->Configure(VehicleTelemetryComponent, VehicleInputComponent);
	VehicleFeedbackComponent->Configure(VehicleTelemetryComponent);

	// Impact detection: chassis hits drive audio/VFX/camera/vibration events.
	if (UPrimitiveComponent* RootPrim = Cast<UPrimitiveComponent>(GetRootComponent()))
	{
		RootPrim->OnComponentHit.AddDynamic(this, &AADVehicle::HandleChassisHit);
	}

	UE_LOG(LogApexDrive, Log, TEXT("Vehicle %s ready (data: %s)."),
		*GetName(), VehicleData ? *VehicleData->DisplayName.ToString() : TEXT("<none>"));
}

void AADVehicle::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	// Possession flow: the controller hands us its EnhancedInputComponent;
	// bindings and mapping context are installed by our input component.
	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	APlayerController* PC = Cast<APlayerController>(Controller);
	if (EnhancedInput && PC)
	{
		VehicleInputComponent->InitializeInput(PC, EnhancedInput);
	}
	else
	{
		UE_LOG(LogApexDrive, Warning, TEXT("%s: input setup requires Enhanced Input (check DefaultInput.ini)."), *GetName());
	}
}

void AADVehicle::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UpdateMovement(DeltaSeconds);
	DrawVehicleDebug();
}

void AADVehicle::UpdateMovement(float DeltaSeconds)
{
	UChaosWheeledVehicleMovementComponent* Wheeled = GetWheeledMovementComponent();
	UChaosVehicleMovementComponent* Movement = GetVehicleMovementComponent();
	if (!Movement || !VehicleHandlingComponent)
	{
		return;
	}

	// Sample wheels first: assists evaluate the CURRENT contact state.
	VehicleHandlingComponent->SampleWheelState();

	const FADVehicleInputState& Input = VehicleInputComponent->GetCurrentInput();
	const float ForwardSpeed = GetVehicleForwardSpeed();

	// --- Steering: speed-sensitive shaping + response/return smoothing -------
	float CommandedSteering = VehicleHandlingComponent->ComputeSteering(Input.Steering, DeltaSeconds, ForwardSpeed);

	// --- Stability assist may counter-steer -----------------------------------
	const float StabilityAdjust = VehicleHandlingComponent->ApplyStabilityAssist(DeltaSeconds);
	CommandedSteering = FMath::Clamp(CommandedSteering + StabilityAdjust, -1.0f, 1.0f);

	// --- Throttle/brake smoothing (rates from the data asset) -----------------
	const float ThrottleRate = VehicleData ? VehicleData->InputResponseSpeed : 6.0f;
	SmoothedThrottle = FMath::FInterpTo(SmoothedThrottle, Input.Throttle, DeltaSeconds, ThrottleRate);
	SmoothedBrake = FMath::FInterpTo(SmoothedBrake, Input.Brake, DeltaSeconds, ThrottleRate);

	// --- Reverse mode state machine --------------------------------------------
	// S is BRAKE while moving forward fast; once nearly stopped it becomes
	// REVERSE. W (throttle) immediately cancels reverse. Never instant-reverse
	// at speed. Threshold comes from the data asset (km/h -> cm/s).
	const float ReverseThresholdCMs = VehicleData ? VehicleData->ReverseTransitionSpeedKMH / CM_PER_S_TO_KMH : 3.0f / CM_PER_S_TO_KMH;
	const bool bCanEnterReverse = !bInReverseMode &&
		Input.Brake > KINDA_SMALL_NUMBER &&
		ForwardSpeed < ReverseThresholdCMs;

	if (bCanEnterReverse)
	{
		bInReverseMode = true;
		UE_LOG(LogApexDrive, Log, TEXT("Vehicle %s entering reverse."), *GetName());
	}
	else if (bInReverseMode && (Input.Throttle > KINDA_SMALL_NUMBER || Input.Brake <= KINDA_SMALL_NUMBER))
	{
		// Throttle or releasing S leaves reverse.
		bInReverseMode = false;
		UE_LOG(LogApexDrive, Log, TEXT("Vehicle %s leaving reverse."), *GetName());
	}

	// --- Assist shaping of propulsion ------------------------------------------
	float CommandedThrottle = SmoothedThrottle;
	float CommandedBrake = SmoothedBrake;

	if (bInReverseMode)
	{
		// S now drives backwards: brake input becomes reverse throttle.
		CommandedThrottle = 0.0f;
		CommandedBrake = 0.0f;
		Movement->SetTargetGear(-1, /*bImmediate*/ true);
		Movement->SetThrottleInput(SmoothedBrake);
		Movement->SetBrakeInput(0.0f);
	}
	else
	{
		CommandedThrottle = VehicleHandlingComponent->ApplyTractionControl(CommandedThrottle, DeltaSeconds);
		CommandedThrottle = VehicleHandlingComponent->ApplySpeedLimiter(CommandedThrottle);
		CommandedBrake = VehicleHandlingComponent->ApplyABS(CommandedBrake, DeltaSeconds);

		// Upgrade scaling (Step 10 plumbing): engine/brake multipliers shape
		// the final Chaos commands; steering/grip/top-speed already applied
		// inside the handling component. Identity set = stock behavior.
		CommandedThrottle = FMath::Clamp(CommandedThrottle * ActiveStatModifiers.EngineMult, 0.0f, 1.0f);
		CommandedBrake = FMath::Clamp(CommandedBrake * ActiveStatModifiers.BrakeMult, 0.0f, 1.0f);

		Movement->SetThrottleInput(CommandedThrottle);
		Movement->SetBrakeInput(CommandedBrake);
	}

	Movement->SetSteeringInput(CommandedSteering);
	Movement->SetHandbrakeInput(Input.bHandbrake);

	// Cache propulsion for the assist evaluation next frame.
	VehicleHandlingComponent->SetPropulsionInputs(SmoothedThrottle, SmoothedBrake);

	// Gear changes: important state change -> log (not every frame) + events.
	if (Wheeled)
	{
		const int32 CurrentGear = Wheeled->GetCurrentGear();
		if (CurrentGear != LastLoggedGear)
		{
			UE_LOG(LogApexDrive, Log, TEXT("Vehicle %s gear %d -> %d."), *GetName(), LastLoggedGear, CurrentGear);
			LastLoggedGear = CurrentGear;
			VehicleAudioComponent->PlayGearShift();
			VehicleFeedbackComponent->OnGearShift();
		}
	}

	LastFrameVelocity = GetVelocity();
}

void AADVehicle::HandleChassisHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	// Impact strength estimate from the speed change into the hit normal.
	const FVector VelocityDelta = LastFrameVelocity - GetVelocity();
	const float ImpactStrength = FVector::DotProduct(VelocityDelta, Hit.Normal);
	if (ImpactStrength <= 0.0f)
	{
		return;
	}

	UE_LOG(LogApexDrive, Log, TEXT("Vehicle %s impact (%.0f)."), *GetName(), ImpactStrength);
	OnVehicleImpact.Broadcast(ImpactStrength);
	VehicleCameraComponent->OnImpact(ImpactStrength);
	VehicleAudioComponent->PlayCollision(ImpactStrength);
	VehicleFeedbackComponent->OnImpact(ImpactStrength);
	VehicleVFXComponent->SpawnCollisionSparks(Hit.ImpactPoint, ImpactStrength);
}

void AADVehicle::UnPossessed()
{
	Super::UnPossessed();

	// Requirement: input clears when possession ends (also removes the IMC).
	VehicleInputComponent->UninitializeInput(nullptr);

	// Zero everything the pipeline last sent so the vehicle coasts to rest.
	SmoothedThrottle = SmoothedBrake = 0.0f;
	bInReverseMode = false;
	VehicleHandlingComponent->ResetHandlingState();
	if (UChaosVehicleMovementComponent* Movement = GetVehicleMovementComponent())
	{
		Movement->SetThrottleInput(0.0f);
		Movement->SetBrakeInput(0.0f);
		Movement->SetSteeringInput(0.0f);
		Movement->SetHandbrakeInput(false);
	}

	UE_LOG(LogApexDrive, Log, TEXT("Vehicle %s unpossessed; input cleared."), *GetName());
}

void AADVehicle::SetVehicleInput(const FADVehicleInputState& NewInput)
{
	VehicleInputComponent->SetVehicleInput(NewInput);
}

FADVehicleInputState AADVehicle::GetVehicleInput() const
{
	// By value: UFUNCTIONs cannot return references.
	return VehicleInputComponent->GetCurrentInput();
}

void AADVehicle::ResetVehicleInput()
{
	VehicleInputComponent->ResetInput();
	SmoothedThrottle = SmoothedBrake = 0.0f;
}

bool AADVehicle::IsVehicleControlledByPlayer() const
{
	// Local player controller only; AI controllers do not count.
	return Cast<APlayerController>(Controller) != nullptr;
}

float AADVehicle::GetVehicleSpeed() const
{
	return GetVelocity().Size();
}

float AADVehicle::GetVehicleForwardSpeed() const
{
	if (const UChaosVehicleMovementComponent* Movement = GetVehicleMovementComponent())
	{
		return Movement->GetForwardSpeed();
	}
	return FVector::DotProduct(GetVelocity(), GetActorForwardVector());
}

UChaosVehicleMovementComponent* AADVehicle::GetVehicleMovementComponent() const
{
	// AWheeledVehiclePawn util; const-safe through const_cast on the
	// non-const engine accessor.
	return const_cast<AADVehicle*>(this)->GetVehicleMovement();
}

UChaosWheeledVehicleMovementComponent* AADVehicle::GetWheeledMovementComponent() const
{
	return Cast<UChaosWheeledVehicleMovementComponent>(GetVehicleMovementComponent());
}

int32 AADVehicle::GetCurrentGear() const
{
	const UChaosWheeledVehicleMovementComponent* Wheeled = GetWheeledMovementComponent();
	return Wheeled ? Wheeled->GetCurrentGear() : 0;
}

float AADVehicle::GetEngineRPM() const
{
	const UChaosWheeledVehicleMovementComponent* Wheeled = GetWheeledMovementComponent();
	return Wheeled ? Wheeled->GetEngineRotationSpeed() : 0.0f;
}

void AADVehicle::HandleCameraAction()
{
	// V / Right Shoulder cycles the camera modes (camera component consumes).
	VehicleCameraComponent->CycleCameraMode();
}

void AADVehicle::HandleLookInput(FVector2D LookAxis)
{
	// Camera-only consumption (Step 5): physics never reads look input.
	VehicleCameraComponent->ApplyLookInput(LookAxis);
}

void AADVehicle::HandleExitAction()
{
	// Relayed to controllers/UI through OnExitVehicleRequested.
	OnExitVehicleRequested.Broadcast();
}

void AADVehicle::HandleResetAction()
{
	// Development-only reset (R): upright, stopped, input cleared.
	VehicleHandlingComponent->ResetVehicleState();
	SmoothedThrottle = SmoothedBrake = 0.0f;
	bInReverseMode = false;
	VehicleInputComponent->ResetInput();
	VehicleCameraComponent->OnVehicleReset();	// deliberate camera snap

	UE_LOG(LogApexDrive, Log, TEXT("Vehicle %s development reset performed."), *GetName());
	OnVehicleResetRequested.Broadcast();
}

//~ IADTrafficControllable (Step 6) ---------------------------------------------
// Traffic commands this pawn through the exact same FADVehicleInputState the
// player uses - no special physics path, no player-only hacks (Step 6 §20).
// The one special case is the standstill handbrake: AADVehicle's brake->reverse
// state machine would otherwise flip a stopped traffic car into reverse gear.

void AADVehicle::TrafficApplyCommand(const FADTrafficCommand& Command)
{
	FADVehicleInputState Input;
	Input.Throttle = Command.Throttle;
	Input.Brake = Command.Brake;
	Input.Steering = Command.Steering;
	Input.bHandbrake = Command.bHandbrake;
	Input.ClampToValidRange();

	if (Input.bHandbrake)
	{
		// Parked at a standstill: handbrake directly (brake input here would
		// arm the bInReverseMode state machine on the next pipeline update).
		Input.Throttle = 0.0f;
		Input.Brake = 0.0f;
		bInReverseMode = false;
	}

	VehicleInputComponent->SetVehicleInput(Input);
}

//~ IADStatModifiable (Step 10) ---------------------------------------------------
// Forwards the set to the handling component (steering/grip/top-speed) and
// stores it for the movement pipeline (engine/brake). Identity = stock.

void AADVehicle::ApplyStatModifiers(const FADVehicleStatModifiers& Modifiers)
{
	ActiveStatModifiers = Modifiers;
	if (VehicleHandlingComponent)
	{
		VehicleHandlingComponent->SetStatModifiers(Modifiers);
	}
}

void AADVehicle::ClearStatModifiers()
{
	ActiveStatModifiers = FADVehicleStatModifiers();
	if (VehicleHandlingComponent)
	{
		VehicleHandlingComponent->SetStatModifiers(ActiveStatModifiers);
	}
}

float AADVehicle::TrafficGetForwardSpeedCMs() const
{
	return GetVehicleForwardSpeed();
}

float AADVehicle::TrafficGetSpeedCMs() const
{
	return GetVehicleSpeed();
}

FVector AADVehicle::TrafficGetVelocity() const
{
	return GetVelocity();
}

bool AADVehicle::TrafficIsPlayerControlled() const
{
	return IsVehicleControlledByPlayer();
}

bool AADVehicle::TrafficIsStaticObstacle() const
{
	// Only parked/blocker Blueprints are static. Player and traffic vehicles
	// move, so perception must apply its heading filter to them.
	return bStaticTrafficObstacle;
}

float AADVehicle::TrafficGetBoundingRadiusCM() const
{
	if (CachedBoundingRadiusCM < 0.0f)
	{
		FVector BoxOrigin, BoxExtent;
		GetActorBounds(false, BoxOrigin, BoxExtent);
		// 2D half-diagonal: conservative radius for the traffic overlap tests.
		CachedBoundingRadiusCM = FMath::Sqrt(FMath::Square(BoxExtent.X) + FMath::Square(BoxExtent.Y));
	}
	return CachedBoundingRadiusCM;
}

void AADVehicle::TrafficOnSpawnedAsTraffic()
{
	bIsTrafficVehicle = true;
}

void AADVehicle::TrafficResetToLane(const FTransform& LaneTransform)
{
	// Upright at the lane transform, motion and input fully zeroed. Mirrors
	// HandleResetAction without the spawn-point semantics.
	SetActorTransform(LaneTransform, /*bSweep*/ false,
		/*OutTeleportDetected*/ nullptr, ETeleportType::TeleportPhysics);

	if (UPrimitiveComponent* RootPrim = Cast<UPrimitiveComponent>(GetRootComponent()))
	{
		RootPrim->SetPhysicsLinearVelocity(FVector::ZeroVector);
		RootPrim->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
	}
	if (UChaosVehicleMovementComponent* Movement = GetVehicleMovementComponent())
	{
		Movement->SetThrottleInput(0.0f);
		Movement->SetBrakeInput(0.0f);
		Movement->SetSteeringInput(0.0f);
		Movement->SetHandbrakeInput(false);
		Movement->SetTargetGear(1, /*bImmediate*/ true);
	}
	VehicleInputComponent->ResetInput();
	SmoothedThrottle = SmoothedBrake = 0.0f;
	bInReverseMode = false;
	CachedBoundingRadiusCM = -1.0f;
	TrafficRecoveryTimeSeconds = GetWorld() ? GetWorld()->GetTimeSeconds() : -1000.0f;

	UE_LOG(LogApexDrive, Verbose, TEXT("Vehicle %s traffic recovery reset applied."), *GetName());
}

bool AADVehicle::TrafficIsRecovering() const
{
	const UWorld* World = GetWorld();
	if (!World || bIsTrafficVehicle == false)
	{
		return false;
	}
	// Grace window: physics has just been teleported; ignore decisions that
	// would immediately re-trigger recovery.
	constexpr float RecoveryGraceSeconds = 1.0f;
	return (World->GetTimeSeconds() - TrafficRecoveryTimeSeconds) < RecoveryGraceSeconds;
}

void AADVehicle::DrawVehicleDebug() const
{
	// Development-only on-screen display + optional debug drawing.
#if !UE_BUILD_SHIPPING
	const UADDeveloperSettings* Settings = GetDefault<UADDeveloperSettings>();
	if (!Settings || !Settings->bShowDebugOverlays)
	{
		return;
	}

	const FADVehicleInputState& Input = VehicleInputComponent->GetCurrentInput();
	const UADVehicleHandlingComponent* Handling = VehicleHandlingComponent;
	const UADVehicleHandlingComponent::FHandlingDebug& HDebug = Handling->GetDebugSnapshot();
	const UChaosWheeledVehicleMovementComponent* Wheeled = GetWheeledMovementComponent();

	const float SpeedKMH = GetVehicleSpeed() * CM_PER_S_TO_KMH;
	const float ForwardKMH = GetVehicleForwardSpeed() * CM_PER_S_TO_KMH;
	const float RPM = Wheeled ? Wheeled->GetEngineRotationSpeed() : 0.0f;

	const FString DriveType = VehicleData
		? (VehicleData->DriveType == EADVehicleDriveType::FrontWheelDrive ? TEXT("FWD")
			: VehicleData->DriveType == EADVehicleDriveType::AllWheelDrive ? TEXT("AWD") : TEXT("RWD"))
		: TEXT("?");

	const UEnum* TypeEnum = StaticEnum<EADVehicleType>();
	const FString Profile = VehicleData && TypeEnum ? TypeEnum->GetNameStringByValue(static_cast<int64>(VehicleData->VehicleType)) : TEXT("?");

	if (GEngine)
	{
		// Per-vehicle key so multiple vehicles don't overwrite each other's line.
		const uint64 Key = static_cast<uint64>(GetUniqueID());
		GEngine->AddOnScreenDebugMessage(Key, -1.0f, FColor::Lime,
			FString::Printf(TEXT("[ApexDrive] %s | %s %s | %.0f km/h (fwd %.0f) | Gear %d | %.0f RPM | T %.2f B %.2f S %+.2f HB %d | Rev %d"),
				*GetName(), *Profile, *DriveType, SpeedKMH, ForwardKMH,
				GetCurrentGear(), RPM,
				Input.Throttle, Input.Brake, Input.Steering, Input.bHandbrake ? 1 : 0,
				bInReverseMode ? 1 : 0));

		// Assist status line.
		GEngine->AddOnScreenDebugMessage(Key + 1, -1.0f, FColor::Yellow,
			FString::Printf(TEXT("[ApexDrive] TC %.2f | ABS %.2f | Stability %.2f | slip %.2f | skid %.2f"),
				HDebug.TractionControlIntervention, HDebug.ABSIntervention, HDebug.StabilityIntervention,
				HDebug.MaxDrivenWheelSlip, HDebug.MaxWheelSkid));

		// Presentation status (Step 4): camera mode/FOV/collision + intensities.
		const UEnum* CamEnum = StaticEnum<EADVehicleCameraMode>();
		const FString CamMode = CamEnum
			? *CamEnum->GetNameStringByValue(static_cast<int64>(VehicleCameraComponent->GetActiveMode()))
			: TEXT("?");
		const FADLookOrbitState& LookOrbit = VehicleCameraComponent->GetLookOrbitState();
		GEngine->AddOnScreenDebugMessage(Key + 2, -1.0f, FColor::Cyan,
			FString::Printf(TEXT("[ApexDrive] Cam %s | FOV %.0f | %s | Look Y %+.0f P %+.0f%s | Audio E%.2f S%.2f W%.2f | Vib E%.2f S%.2f B%.2f"),
				*CamMode, VehicleCameraComponent->GetCurrentFOV(),
				VehicleCameraComponent->IsCameraColliding() ? TEXT("COLLIDING") : TEXT("clear"),
				LookOrbit.OrbitYaw, LookOrbit.OrbitPitch,
				LookOrbit.bLookHeld ? TEXT(" held") : TEXT(""),
				VehicleAudioComponent->GetEngineIntensity(), VehicleAudioComponent->GetSlipIntensity(),
				VehicleAudioComponent->GetWindIntensity(),
				VehicleFeedbackComponent->GetEngineVibrationIntensity(),
				VehicleFeedbackComponent->GetSlipVibrationIntensity(),
				VehicleFeedbackComponent->GetBrakeVibrationIntensity()));
	}

	// --- Optional debug drawing ------------------------------------------------
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Forward vector (green) and velocity (blue).
	DrawDebugArrow(World, GetActorLocation(), GetActorLocation() + GetActorForwardVector() * 200.0f, FColor::Green);
	if (GetVelocity().SizeSquared() > 1.0f)
	{
		DrawDebugArrow(World, GetActorLocation(), GetActorLocation() + GetVelocity() * 0.2f, FColor::Blue);
	}

	// Center of mass.
	if (VehicleData && !VehicleData->CenterOfMassOffset.IsZero())
	{
		const FVector COM = GetActorTransform().TransformPosition(VehicleData->CenterOfMassOffset);
		::DrawDebugSphere(World, COM, 12.0f, 12, FColor::Magenta, false, -1.0f, SDPG_World);
	}

	// Steering direction: short arrow rotated by the commanded steering.
	if (const UChaosVehicleMovementComponent* Movement = GetVehicleMovementComponent())
	{
		const float Steer = Movement->GetSteeringInput();
		const FRotator YawRot(0.0f, Steer * 35.0f, 0.0f);
		const FVector SteerDir = YawRot.RotateVector(GetActorForwardVector());
		DrawDebugArrow(World, GetActorLocation(), GetActorLocation() + SteerDir * 150.0f, FColor::Orange);
	}
#endif
}
