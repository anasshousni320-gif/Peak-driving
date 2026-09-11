// ADVehicleCameraComponent.h - Modular vehicle camera system.
// Location: Source/ApexDrive/Presentation/ADVehicleCameraComponent.h
//
// Owns a USpringArmComponent + UCameraComponent pair created on the vehicle.
// All tuning comes from UADVehicleCameraDataAsset. This component never
// touches vehicle physics; it reads pose/speed only. Shake is small,
// bounded, data-driven rotational wobble computed here (no engine shake
// asset required).
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ADCameraTypes.h"
#include "ADVehicleCameraComponent.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UADVehicleCameraDataAsset;
class UADGameUserSettings;
class AADVehicle;
struct FADVehicleInputState;

/**
 * UADVehicleCameraComponent
 *
 * Modes: ThirdPerson, CloseChase (smooth chase), Hood, Bumper, FirstPerson.
 * Chase modes: position/rotation lag, speed FOV, velocity look-ahead,
 * driver look orbit, spring-arm collision probe, steering/accel/brake tilt,
 * bounded shake, smooth mode transitions, reset snap support.
 * The active mode persists in player settings (UADGameUserSettings).
 */
UCLASS(ClassGroup = (ApexDrive), meta = (BlueprintSpawnableComponent))
class UADVehicleCameraComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UADVehicleCameraComponent();

	//~ UActorComponent interface
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Camera profile asset. Assigned on this component in the vehicle Blueprint. */
	UPROPERTY(EditDefaultsOnly, Category = "ApexDrive|Camera")
	TObjectPtr<UADVehicleCameraDataAsset> CameraData = nullptr;

	/** Called by AADVehicle (BeginPlay): creates the spring arm + camera. */
	void Configure(AADVehicle* InVehicle);

	/** Cycle ThirdPerson -> CloseChase -> Hood -> Bumper -> FirstPerson -> ...
	 *  Persists the new mode in player settings and broadcasts
	 *  OnCameraModeChanged. */
	void CycleCameraMode();

	/** Set a specific camera mode (settings UI / Blueprint). Same persistence
	 *  and broadcast contract as CycleCameraMode; no-op when already active. */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Camera")
	void SetCameraMode(EADVehicleCameraMode NewMode);

	/**
	 * Driver look orbit (IA_VehicleLook, Step 5). Input events accumulate here
	 * and are consumed once by the next camera tick: a stationary stick then
	 * stops orbiting, and mouse deltas stay frame-safe. Pass (0, 0) on the
	 * look Completed event to release the orbit (starts the return timer).
	 * Axis1 = yaw rate (-1..1, + = camera orbits left), Axis2 = pitch rate
	 * (-1..1, + = look up). Consumed only by chase modes (ThirdPerson/CloseChase).
	 */
	UFUNCTION(BlueprintCallable, Category = "ApexDrive|Camera")
	void ApplyLookInput(FVector2D LookAxis);

	/** Current look-orbit state (offsets, hold timer) - debug + tests. */
	UFUNCTION(BlueprintPure, Category = "ApexDrive|Camera")
	FADLookOrbitState GetLookOrbitState() const { return LookOrbit; }

	/** Advances the look-orbit state machine (integrate -> hold -> delayed
	 *  return). Driven by TickComponent; public for testability. */
	void UpdateLookOrbit(float DeltaTime);

	/** Fired when the camera mode changed (cycle or settings restore). */
	UPROPERTY(BlueprintAssignable, Category = "ApexDrive|Camera")
	FADVehicleCameraModeChanged OnCameraModeChanged;

	/** Deliberate snap (development reset): no interpolation this frame. */
	void OnVehicleReset();

	/** Called by the pawn when the chassis impacts something. */
	void OnImpact(float ImpactStrength);

	//~ Debug ----------------------------------------------------------------
	EADVehicleCameraMode GetActiveMode() const { return ActiveMode; }
	float GetCurrentFOV() const;
	/** True while the collision probe shortened the arm (inferred). */
	bool IsCameraColliding() const;

protected:
	//~ UActorComponent interface
	virtual void BeginPlay() override;

private:
	/** Per-mode arm configuration (chase distances or fixed offsets). */
	void ApplyModeTargets(float& OutArmLength, FVector& OutSocketOffset, bool& bOutFixedToVehicle) const;

	/** Applies data-asset tilt + bounded shake to the camera rotation. */
	FRotator ApplyFeedbackRotation(const FRotator& BaseRotation, float DeltaTime);

	UPROPERTY()
	TObjectPtr<USpringArmComponent> SpringArm = nullptr;

	UPROPERTY()
	TObjectPtr<UCameraComponent> Camera = nullptr;

	UPROPERTY()
	TObjectPtr<AADVehicle> Vehicle = nullptr;

	EADVehicleCameraMode ActiveMode = EADVehicleCameraMode::ThirdPerson;

	// Mode transition interpolation.
	float TransitionAlpha = 1.0f;					// 1 = settled
	float TransitionFromLength = 0.0f;
	float TransitionToLength = 0.0f;
	FVector TransitionFromOffset = FVector::ZeroVector;
	FVector TransitionToOffset = FVector::ZeroVector;

	// Chase state.
	float SmoothedYaw = 0.0f;
	FRotator SmoothedLookRotation = FRotator::ZeroRotator;
	bool bSmoothedLookInitialized = false;

	// Feedback state.
	float CollisionShakeRemaining = 0.0f;			// s of shake left
	float ShakePhase = 0.0f;						// wobble phase accumulator
	float TiltRollCurrent = 0.0f;
	float TiltPitchCurrent = 0.0f;

	// Look orbit (Step 5).
	FADLookOrbitState LookOrbit;

	/** Look events accumulated since the last tick (consumed once per tick,
	 *  so a stationary stick stops orbiting and mouse deltas are frame-safe). */
	FVector2D LookAxisPending = FVector2D::ZeroVector;

	/** Last camera mode saved into UADGameUserSettings (deduplicates restores).
	 *  Stored as the settings class stores it: a validated uint8. Casting to
	 *  the typed enum is this component's job because Presentation may not be
	 *  included by Core (architecture layer rule). */
	uint8 SettingsCameraMode = static_cast<uint8>(EADVehicleCameraMode::ThirdPerson);

	bool bSnapNextTick = false;
	bool bConfigured = false;
};
