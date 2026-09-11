// ADVehicleCameraComponent.cpp - Implementation of UADVehicleCameraComponent.
// Location: Source/ApexDrive/Presentation/ADVehicleCameraComponent.cpp
#include "Presentation/ADVehicleCameraComponent.h"

#include "ApexDrive.h" // LogApexDrive
#include "Core/ADDeveloperSettings.h"
#include "Core/ADGameUserSettings.h"
#include "Presentation/ADVehicleCameraDataAsset.h"
#include "Vehicles/ADVehicle.h"
#include "Vehicles/ADVehicleTypes.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "DrawDebugHelpers.h"
#include "CollisionQueryParams.h"

namespace
{
	constexpr float CM_PER_S_TO_KMH = 0.036f;

	/** Chase pitch (degrees) so the camera looks at the vehicle's cockpit area. */
	float ComputeChasePitch(float CameraHeight, float LookAtHeight, float Distance)
	{
		const float HeightDelta = FMath::Max(CameraHeight - LookAtHeight, 1.0f);
		return -FMath::RadiansToDegrees(FMath::Atan2(HeightDelta, FMath::Max(Distance, 1.0f)));
	}
}

UADVehicleCameraComponent::UADVehicleCameraComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UADVehicleCameraComponent::Configure(AADVehicle* InVehicle)
{
	Vehicle = InVehicle;
	bConfigured = (Vehicle != nullptr && CameraData != nullptr);
	if (!bConfigured)
	{
		UE_LOG(LogApexDrive, Warning, TEXT("Vehicle camera not configured: missing vehicle or CameraData."));
		return;
	}

	AActor* Owner = GetOwner();
	check(Owner);

	// Spring arm + camera, owned by the vehicle, created once.
	SpringArm = NewObject<USpringArmComponent>(Owner, TEXT("ADVehicleSpringArm"));
	SpringArm->SetupAttachment(Owner->GetRootComponent());
	SpringArm->TargetArmLength = CameraData->CameraDistance;
	SpringArm->bEnableCameraLag = true;
	SpringArm->CameraLagSpeed = CameraData->PositionLagSpeed;
	// Rotation smoothing is done manually (SmoothedYaw) for deterministic chase.
	SpringArm->bEnableCameraRotationLag = false;
	// Custom sphere probe in Tick; the built-in line probe stays off.
	SpringArm->bDoCollisionTest = false;
	// Never inherit vehicle roll: prevents camera flipping when the car rolls.
	SpringArm->bInheritRoll = false;
	SpringArm->bInheritPitch = false;
	SpringArm->bInheritYaw = false;
	SpringArm->RegisterComponent();

	Camera = NewObject<UCameraComponent>(Owner, TEXT("ADVehicleCamera"));
	Camera->SetupAttachment(SpringArm, USpringArmComponent::SocketName);
	Camera->SetFieldOfView(CameraData->BaseFOV);
	Camera->RegisterComponent();

	PrimaryComponentTick.SetTickFunctionEnable(true);

	// Persisted camera mode (player settings): restore what the player used
	// last session. UADGameUserSettings stores a validated uint8; the typed
	// cast lives here because Core may not include Presentation headers.
	if (const UADGameUserSettings* UserSettings = UADGameUserSettings::GetAdGameUserSettings())
	{
		const uint8 StoredMode = UserSettings->GetVehicleCameraMode();
		if (UADGameUserSettings::IsValidVehicleCameraModeValue(StoredMode) &&
			StoredMode != SettingsCameraMode)
		{
			ActiveMode = static_cast<EADVehicleCameraMode>(StoredMode);
			SettingsCameraMode = StoredMode;
			OnCameraModeChanged.Broadcast(ActiveMode);
			UE_LOG(LogApexDrive, Log, TEXT("Camera mode restored from player settings (%d)."), static_cast<int32>(StoredMode));
		}
	}

	UE_LOG(LogApexDrive, Log, TEXT("Vehicle camera configured on %s."), *Owner->GetName());
}

void UADVehicleCameraComponent::BeginPlay()
{
	Super::BeginPlay();
	if (bConfigured)
	{
		// First tick snaps to the initial mode without interpolation.
		bSnapNextTick = true;
	}
}

void UADVehicleCameraComponent::CycleCameraMode()
{
	if (!bConfigured)
	{
		return;
	}

	const int32 ModeCount = static_cast<int32>(EADVehicleCameraMode::FirstPerson) + 1;
	const EADVehicleCameraMode NextMode = static_cast<EADVehicleCameraMode>(
		(static_cast<int32>(ActiveMode) + 1) % ModeCount);
	SetCameraMode(NextMode);
}

void UADVehicleCameraComponent::SetCameraMode(EADVehicleCameraMode NewMode)
{
	if (NewMode == ActiveMode)
	{
		return;
	}

	// Capture the current arm state as the transition source (when the arm
	// exists; unconfigured/test components settle instantly instead).
	if (SpringArm)
	{
		TransitionFromLength = SpringArm->TargetArmLength;
		TransitionFromOffset = SpringArm->SocketOffset;
		TransitionAlpha = 0.0f;
	}
	ActiveMode = NewMode;

	// Keep the mode across sessions (player settings, not vehicle config).
	if (bConfigured)
	{
		if (UADGameUserSettings* UserSettings = UADGameUserSettings::GetAdGameUserSettings())
		{
			UserSettings->SetVehicleCameraMode(static_cast<uint8>(ActiveMode));
		}
		SettingsCameraMode = static_cast<uint8>(ActiveMode);
	}
	OnCameraModeChanged.Broadcast(ActiveMode);

	const UEnum* ModeEnum = StaticEnum<EADVehicleCameraMode>();
	UE_LOG(LogApexDrive, Log, TEXT("Camera mode -> %s."),
		ModeEnum ? *ModeEnum->GetNameStringByValue(static_cast<int64>(ActiveMode)) : TEXT("?"));
}

void UADVehicleCameraComponent::OnVehicleReset()
{
	// Deliberate snap: no interpolation this frame. The look orbit returns to
	// the follow camera as part of the reset.
	bSnapNextTick = true;
	CollisionShakeRemaining = 0.0f;
	LookOrbit.Reset();
}

void UADVehicleCameraComponent::OnImpact(float ImpactStrength)
{
	if (!CameraData)
	{
		return;
	}
	// Bound: at most ~0.6 s of shake, amplitude from the data asset.
	CollisionShakeRemaining = FMath::Clamp(ImpactStrength * 0.3f, 0.0f, 0.6f);
}

void UADVehicleCameraComponent::ApplyLookInput(FVector2D LookAxis)
{
	if (!CameraData || CameraData->LookOrbitStrength <= 0.0f)
	{
		return;
	}

	// Orbit applies to chase modes only; fixed modes have no follow camera.
	const bool bChaseMode = ActiveMode == EADVehicleCameraMode::ThirdPerson ||
		ActiveMode == EADVehicleCameraMode::CloseChase;
	if (!bChaseMode)
	{
		return;
	}

	// Accumulate until the next tick consumes it: a stationary stick then
	// stops orbiting (no repeated integration), and several input events in
	// one frame add up instead of dropping. Sensitivity/dead zone were
	// already applied by UADVehicleInputComponent.
	if (!LookAxis.IsNearlyZero(1.0e-3f))
	{
		LookAxisPending += LookAxis;
	}
}

void UADVehicleCameraComponent::UpdateLookOrbit(float DeltaTime)
{
	const UADVehicleCameraDataAsset* D = CameraData;
	if (!D || D->LookOrbitStrength <= 0.0f)
	{
		return;
	}

	if (!LookAxisPending.IsNearlyZero(1.0e-3f))
	{
		// Integrate the accumulated axis at the real frame delta.
		LookOrbit.OrbitYaw = FMath::Clamp(
			LookOrbit.OrbitYaw - LookAxisPending.X * D->LookYawRate * DeltaTime,
			-D->MaxOrbitYaw, D->MaxOrbitYaw);
		LookOrbit.OrbitPitch = FMath::Clamp(
			LookOrbit.OrbitPitch + LookAxisPending.Y * D->LookPitchRate * DeltaTime,
			-D->MaxOrbitPitch, D->MaxOrbitPitch);
		LookAxisPending = FVector2D::ZeroVector;
		LookOrbit.SecondsSinceInput = 0.0f;
		LookOrbit.bLookHeld = true;
		return;
	}

	// No input this frame: hold the orbit, then ease back to the follow cam.
	LookOrbit.bLookHeld = false;
	LookOrbit.SecondsSinceInput += DeltaTime;
	if (LookOrbit.SecondsSinceInput >= D->LookReturnDelay)
	{
		LookOrbit.OrbitYaw = FMath::FInterpTo(LookOrbit.OrbitYaw, 0.0f, DeltaTime, D->LookReturnSpeed);
		LookOrbit.OrbitPitch = FMath::FInterpTo(LookOrbit.OrbitPitch, 0.0f, DeltaTime, D->LookReturnSpeed);
		if (FMath::IsNearlyZero(LookOrbit.OrbitYaw) && FMath::IsNearlyZero(LookOrbit.OrbitPitch))
		{
			LookOrbit.OrbitYaw = 0.0f;
			LookOrbit.OrbitPitch = 0.0f;
		}
	}
}

void UADVehicleCameraComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const UADVehicleCameraDataAsset* D = CameraData;
	AADVehicle* V = Vehicle;
	if (!bConfigured || !D || !V || !SpringArm || !Camera)
	{
		return;
	}
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const bool bMotionFX = GetDefault<UADDeveloperSettings>()->bEnableCameraMotionEffects;
	const FADVehicleInputState& Input = V->GetVehicleInputComponent()
		? V->GetVehicleInputComponent()->GetCurrentInput()
		: FADVehicleInputState();
	const float SpeedKMH = V->GetVehicleSpeed() * CM_PER_S_TO_KMH;
	const float SpeedCMs = V->GetVehicleSpeed();

	// --- Look orbit (Step 5): consume pending input, run hold/return state ------
	UpdateLookOrbit(DeltaTime);

	// --- Per-mode targets -------------------------------------------------------
	float TargetLength = D->CameraDistance;
	FVector TargetOffset = FVector::ZeroVector;
	switch (ActiveMode)
	{
	case EADVehicleCameraMode::ThirdPerson:
		TargetLength = D->CameraDistance;
		TargetOffset = FVector(0.0f, D->CameraSideOffset, D->CameraHeight);
		break;
	case EADVehicleCameraMode::CloseChase:
		TargetLength = D->CloseChaseDistance;
		TargetOffset = FVector(0.0f, D->CameraSideOffset, D->CameraHeight * 0.85f);
		break;
	case EADVehicleCameraMode::Hood:
		TargetLength = 0.0f;
		TargetOffset = D->HoodCameraOffset;
		break;
	case EADVehicleCameraMode::Bumper:
		TargetLength = 0.0f;
		TargetOffset = D->BumperCameraOffset;
		break;
	case EADVehicleCameraMode::FirstPerson:
		TargetLength = 0.0f;
		TargetOffset = D->FirstPersonInteriorOffset;
		break;
	}

	// --- Mode transition blending -------------------------------------------------
	const bool bChaseMode = ActiveMode == EADVehicleCameraMode::ThirdPerson || ActiveMode == EADVehicleCameraMode::CloseChase;
	if (TransitionAlpha < 1.0f)
	{
		TransitionAlpha = FMath::Min(TransitionAlpha + DeltaTime / FMath::Max(D->TransitionDuration, 0.05f), 1.0f);
		const float Blend = FMath::SmoothStep(0.0f, 1.0f, TransitionAlpha);
		TransitionToLength = TargetLength;
		TransitionToOffset = TargetOffset;
		TargetLength = FMath::Lerp(TransitionFromLength, TransitionToLength, Blend);
		TargetOffset = FMath::Lerp(TransitionFromOffset, TransitionToOffset, Blend);
	}

	// --- Chase yaw follow + look-ahead ---------------------------------------------
	// Camera yaw follows the vehicle's velocity direction (look-ahead), not the
	// body yaw, so drifting shows the car swinging under the camera.
	float DesiredYaw = 0.0f;
	if (bChaseMode)
	{
		const FTransform& VehicleTransform = V->GetActorTransform();
		const FVector LocalVelocity = VehicleTransform.InverseTransformVectorNoScale(V->GetVelocity());

		// Look-ahead: lead into the direction of travel; clamp to data limits.
		// LookAheadDistance is a designer multiplier: 120 cm = neutral (1.0x).
		const float LookAheadScale = D->LookAheadDistance / 120.0f;
		const float ForwardLook = FMath::Clamp(LocalVelocity.X * 0.12f * LookAheadScale, 0.0f, D->MaxLookAhead);
		const float LateralShift = FMath::Clamp(LocalVelocity.Y * 0.10f, -D->MaxLookAhead * 0.35f, D->MaxLookAhead * 0.35f);
		TargetOffset += FVector(-ForwardLook * 0.15f, LateralShift, 0.0f);

		// Steering swings the camera slightly into the turn (return-to-center
		// is automatic: input release -> yaw returns to velocity direction).
		const float SteerLead = Input.Steering * 12.0f;
		const float VelocityYaw = (SpeedCMs > 30.0f)
			? FMath::RadiansToDegrees(FMath::Atan2(LocalVelocity.Y, FMath::Max(LocalVelocity.X, 1.0f))) * 0.35f
			: 0.0f;
		DesiredYaw = FMath::Clamp(VelocityYaw + SteerLead, -35.0f, 35.0f);

		// Driver look orbit (Step 5): yaw offset rides on top of the automatic
		// chase direction, outside the follow clamp but bounded by MaxOrbitYaw.
		// While held, the follow lag keeps running underneath, so velocity
		// drift stays active behind the orbit.
		const float TotalYaw = DesiredYaw + LookOrbit.OrbitYaw;
		SmoothedYaw = bSnapNextTick ? TotalYaw : FMath::FInterpTo(SmoothedYaw, TotalYaw, DeltaTime, D->RotationLagSpeed);
	}
	else
	{
		SmoothedYaw = bSnapNextTick ? 0.0f : FMath::FInterpTo(SmoothedYaw, 0.0f, DeltaTime, D->RotationLagSpeed);
	}

	// Orbit pitch rides on the chase pitch. Safety bound: MaxOrbitPitch is
	// clamped to 60 in the data asset and the chase pitch is shallow, so the
	// sum stays inside the ~90 deg FRotator pitch gimbal limit.
	const float ChasePitch = bChaseMode
		? ComputeChasePitch(D->CameraHeight, D->LookAtHeight, TargetLength) + LookOrbit.OrbitPitch
		: 0.0f;

	// --- Collision probe (sphere trace pivot -> desired camera location) ----------
	const FVector Pivot = V->GetActorLocation() + FVector(0, 0, D->LookAtHeight);
	const FRotator ChaseRotation(ChasePitch, 0.0f, 0.0f);
	FVector DesiredCameraLocation = Pivot;
	if (bChaseMode && TargetLength > 1.0f)
	{
		const FVector BackDir = -V->GetActorForwardVector().GetSafeNormal2D();
		DesiredCameraLocation = Pivot + ((BackDir * TargetLength) + TargetOffset);
		DesiredCameraLocation.Z = FMath::Max(DesiredCameraLocation.Z, V->GetActorLocation().Z + 30.0f);
	}

	float FinalLength = TargetLength;
	if (bChaseMode && TargetLength > 1.0f)
	{
		FHitResult ProbeHitResult;
		const FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ADVehicleCameraProbe), /*bTraceComplex*/ false, V);
		const bool bHit = World->SweepSingleByChannel(
			ProbeHitResult, Pivot, DesiredCameraLocation, FQuat::Identity,
			ECollisionChannel::ECC_Camera,
			FCollisionShape::MakeSphere(15.0f), QueryParams);

		if (bHit && ProbeHitResult.Distance < TargetLength)
		{
			// Shorten, then recover smoothly (interpolation below).
			FinalLength = FMath::Max(ProbeHitResult.Distance - 10.0f, D->MinCameraDistance);
		}
	}

	// --- Apply to arm -----------------------------------------------------------------
	if (bSnapNextTick)
	{
		SpringArm->TargetArmLength = FinalLength;
		SpringArm->SocketOffset = TargetOffset;
		SpringArm->SetRelativeRotation(FRotator(ChasePitch, SmoothedYaw, 0.0f));
		Camera->SetRelativeRotation(FRotator::ZeroRotator);
		Camera->SetFieldOfView(D->BaseFOV);
		bSnapNextTick = false;
	}
	else
	{
		// Arm length: position-lag style smoothing gives the smooth collision
		// recovery required by Part 3.
		SpringArm->TargetArmLength = FMath::FInterpTo(SpringArm->TargetArmLength, FinalLength, DeltaTime, D->PositionLagSpeed);
		SpringArm->SocketOffset = TargetOffset;
		SpringArm->SetRelativeRotation(FRotator(ChasePitch, SmoothedYaw, 0.0f));
	}

	// --- FOV: speed-sensitive ---------------------------------------------------------
	const float FOVFraction = FMath::Clamp(SpeedKMH / FMath::Max(D->FOVSpeedKMH, 1.0f), 0.0f, 1.0f);
	const float TargetFOV = FMath::Lerp(D->BaseFOV, D->MaxFOV, FOVFraction);
	Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView, TargetFOV, DeltaTime, 4.0f));

	// --- Tilt + shake (bounded, accessibility-gated) ------------------------------------
	const FRotator BaseRotation = FRotator::ZeroRotator;
	const FRotator FeedbackRotation = ApplyFeedbackRotation(BaseRotation, DeltaTime * (bMotionFX ? 1.0f : 0.0f));
	Camera->SetRelativeRotation(FeedbackRotation);

	// --- Debug drawing (development only) -------------------------------------------------
#if !UE_BUILD_SHIPPING
	if (GetDefault<UADDeveloperSettings>()->bShowDebugOverlays && World)
	{
		const FVector CamLoc = Camera->GetComponentLocation();
		::DrawDebugPoint(World, Pivot, 10.0f, FColor::Yellow, false, -1.0f, SDPG_World);			// camera target
		::DrawDebugLine(World, Pivot, CamLoc, FColor::Cyan, false, -1.0f, SDPG_World, 1.0f);		// camera trace
		::DrawDebugPoint(World, CamLoc, 10.0f, FColor::Red, false, -1.0f, SDPG_World);				// spring position
		::DrawDebugDirectionalArrow(World, V->GetActorLocation(),
			V->GetActorLocation() + V->GetActorForwardVector() * 250.0f, 40.0f, FColor::Green, false, -1.0f, SDPG_World, 1.0f);
		if (bChaseMode)
		{
			::DrawDebugDirectionalArrow(World, V->GetActorLocation(),
				V->GetActorLocation() + V->GetVelocity().GetSafeNormal() * 200.0f, 30.0f, FColor::Blue, false, -1.0f, SDPG_World, 1.0f);
		}
	}
#endif
}

FRotator UADVehicleCameraComponent::ApplyFeedbackRotation(const FRotator& BaseRotation, float DeltaTime)
{
	const UADVehicleCameraDataAsset* D = CameraData;
	AADVehicle* V = Vehicle;
	if (!D || !V || DeltaTime <= 0.0f)
	{
		return BaseRotation;
	}

	const FADVehicleInputState& Input = V->GetVehicleInputComponent()
		? V->GetVehicleInputComponent()->GetCurrentInput()
		: FADVehicleInputState();
	const float SpeedKMH = V->GetVehicleSpeed() * CM_PER_S_TO_KMH;

	// --- Tilts: steering roll, accel/brake pitch (smoothed) ----------------------
	const float TargetRoll = -Input.Steering * D->SteeringCameraTilt;
	const float Longitudinal = Input.Throttle - Input.Brake;
	const float TargetPitchTilt = Longitudinal > 0.0f
		? Longitudinal * D->AccelerationCameraTilt
		: Longitudinal * D->BrakingCameraTilt;

	TiltRollCurrent = FMath::FInterpTo(TiltRollCurrent, TargetRoll, DeltaTime, 6.0f);
	TiltPitchCurrent = FMath::FInterpTo(TiltPitchCurrent, TargetPitchTilt, DeltaTime, 6.0f);

	// --- Shake: high-speed + collision, bounded amplitude -------------------------
	float ShakeAmplitude = 0.0f;
	const float SpeedFraction = FMath::Clamp(
		(SpeedKMH - D->HighSpeedShakeThresholdKMH) / FMath::Max(D->HighSpeedShakeThresholdKMH, 1.0f), 0.0f, 1.0f);
	ShakeAmplitude += SpeedFraction * D->HighSpeedShakeStrength;

	if (CollisionShakeRemaining > 0.0f)
	{
		CollisionShakeRemaining = FMath::Max(0.0f, CollisionShakeRemaining - (1.0f / 60.0f));
		ShakeAmplitude += D->CollisionShakeStrength * (CollisionShakeRemaining / 0.6f);
	}

	ShakePhase += DeltaTime * 25.0f;
	const float WobbleRoll = FMath::Sin(ShakePhase * 1.7f) * ShakeAmplitude * 0.35f;
	const float WobblePitch = FMath::Sin(ShakePhase * 2.3f) * ShakeAmplitude * 0.35f;

	return BaseRotation + FRotator(TiltPitchCurrent + WobblePitch, 0.0f, TiltRollCurrent + WobbleRoll);
}

float UADVehicleCameraComponent::GetCurrentFOV() const
{
	return Camera ? Camera->FieldOfView : 0.0f;
}

bool UADVehicleCameraComponent::IsCameraColliding() const
{
	return SpringArm && SpringArm->TargetArmLength < (CameraData ? CameraData->MinCameraDistance + 1.0f : 0.0f);
}
