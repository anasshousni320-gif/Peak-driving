// ADVehicleInputComponent.h - Vehicle input collection via Enhanced Input.
// Location: Source/ApexDrive/Vehicles/ADVehicleInputComponent.h
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ADVehicleTypes.h"
#include "ADVehicleInputComponent.generated.h"

class UEnhancedInputComponent;
class UInputAction;
class UInputMappingContext;
class APlayerController;

// Delegates FADVehicleExitAction / FADVehicleCameraAction are declared in
// ADVehicleTypes.h so both the pawn and this component use the same types.

/**
 * UADVehicleInputComponent
 *
 * Collects Enhanced Input into FADVehicleInputState. Responsibilities end
 * there: no physics, no camera, no UI. The owning AADVehicle smooths and
 * forwards the state to the Chaos movement component.
 *
 * The Input Actions / Mapping Context are assigned per-vehicle in the
 * Blueprint child (BP_TestVehicle) so C++ stays asset-free.
 */
UCLASS(ClassGroup = (ApexDrive), meta = (BlueprintSpawnableComponent))
class UADVehicleInputComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UADVehicleInputComponent();

	/** Current raw (dead-zoned, pre-smoothing) driver input. Plain C++ accessor:
	 *  const-ref returns are not allowed on UFUNCTIONs; the pawn exposes a
	 *  by-value BlueprintPure copy via AADVehicle::GetVehicleInput. */
	const FADVehicleInputState& GetCurrentInput() const { return RawInput; }

	/** Overwrites the input state (clamped). Used by tests and future AI drivers. */
	void SetVehicleInput(const FADVehicleInputState& NewInput);

	/** Zeros the state. Called on unpossess. */
	void ResetInput();

	/** True between InitializeInput and UninitializeInput. */
	bool IsInputEnabled() const { return bInputEnabled; }

	/** Applies DeadZone to an analog value in [-1,1], with rescaling. Public for testability. */
	float ApplyDeadZone(float AxisValue) const;

	/** Applies LookDeadZone to an analog look axis in [-1,1], with rescaling.
	 *  Public for testability. */
	float ApplyLookDeadZone(float AxisValue) const;

	/**
	 * Binds the Enhanced Input actions and adds the mapping context to the
	 * local player. Called by AADVehicle::SetupPlayerInputComponent.
	 */
	void InitializeInput(APlayerController* PlayerController, UEnhancedInputComponent* InputComponent);

	/** Removes the mapping context and resets state. Accepts null: falls back to the cached controller. */
	void UninitializeInput(APlayerController* PlayerController);

	/** Look input processed (dead zone + sensitivity applied). Broadcast on
	 *  Triggered and on Completed (with a zero vector = stick centered).
	 *  Consumed by the vehicle camera component (Step 5 orbit). */
	UPROPERTY(BlueprintAssignable, Category = "ApexDrive|Vehicle")
	FADVehicleLookInput OnLookInput;

	/** Exit action pressed (relayed by AADVehicle to its possessable-pawn API). */
	UPROPERTY(BlueprintAssignable, Category = "ApexDrive|Vehicle")
	FADVehicleExitAction OnExitAction;

	/** Camera-change action pressed (future camera system). */
	UPROPERTY(BlueprintAssignable, Category = "ApexDrive|Vehicle")
	FADVehicleCameraAction OnCameraAction;

	/** Development reset action (R) pressed. */
	UPROPERTY(BlueprintAssignable, Category = "ApexDrive|Vehicle")
	FADVehicleResetAction OnResetAction;

protected:
	//~ UActorComponent interface
	virtual void BeginPlay() override;

private:
	// --- Action handlers (bound in InitializeInput) -------------------------
	UFUNCTION()
	void OnThrottleAction(const struct FInputActionValue& Value);

	UFUNCTION()
	void OnBrakeAction(const struct FInputActionValue& Value);

	UFUNCTION()
	void OnSteeringAction(const struct FInputActionValue& Value);

	UFUNCTION()
	void OnHandbrakeAction(const struct FInputActionValue& Value);

	UFUNCTION()
	void OnHornAction(const struct FInputActionValue& Value);

	UFUNCTION()
	void OnLookAction(const struct FInputActionValue& Value);

	UFUNCTION()
	void OnCameraToggleAction(const struct FInputActionValue& Value);

	UFUNCTION()
	void OnExitVehicleAction(const struct FInputActionValue& Value);

	UFUNCTION()
	void OnResetVehicleAction(const struct FInputActionValue& Value);

	// --- Assets assigned in the vehicle Blueprint ---------------------------
	UPROPERTY(EditDefaultsOnly, Category = "ApexDrive|Vehicle|Input")
	TObjectPtr<const UInputMappingContext> VehicleMappingContext = nullptr;

	UPROPERTY(EditDefaultsOnly, Category = "ApexDrive|Vehicle|Input")
	TObjectPtr<const UInputAction> ThrottleAction = nullptr;

	UPROPERTY(EditDefaultsOnly, Category = "ApexDrive|Vehicle|Input")
	TObjectPtr<const UInputAction> BrakeAction = nullptr;

	UPROPERTY(EditDefaultsOnly, Category = "ApexDrive|Vehicle|Input")
	TObjectPtr<const UInputAction> SteeringAction = nullptr;

	UPROPERTY(EditDefaultsOnly, Category = "ApexDrive|Vehicle|Input")
	TObjectPtr<const UInputAction> HandbrakeAction = nullptr;

	UPROPERTY(EditDefaultsOnly, Category = "ApexDrive|Vehicle|Input")
	TObjectPtr<const UInputAction> LookAction = nullptr;

	UPROPERTY(EditDefaultsOnly, Category = "ApexDrive|Vehicle|Input")
	TObjectPtr<const UInputAction> CameraAction = nullptr;

	UPROPERTY(EditDefaultsOnly, Category = "ApexDrive|Vehicle|Input")
	TObjectPtr<const UInputAction> ExitAction = nullptr;

	UPROPERTY(EditDefaultsOnly, Category = "ApexDrive|Vehicle|Input")
	TObjectPtr<const UInputAction> HornAction = nullptr;

	/** Development reset (R). Optional: not bound when null. */
	UPROPERTY(EditDefaultsOnly, Category = "ApexDrive|Vehicle|Input")
	TObjectPtr<const UInputAction> ResetAction = nullptr;

	// --- Tuning --------------------------------------------------------------
	/** Analog dead zone applied in C++ (assets may add their own modifiers). */
	UPROPERTY(EditDefaultsOnly, Category = "ApexDrive|Vehicle|Input", meta = (ClampMin = "0.0", ClampMax = "0.5"))
	float DeadZone = 0.15f;

	/** Multiplier for steering after dead zone. */
	UPROPERTY(EditDefaultsOnly, Category = "ApexDrive|Vehicle|Input", meta = (ClampMin = "0.1", ClampMax = "3.0"))
	float SteeringSensitivity = 1.0f;

	/** Analog look dead zone (right stick). Mouse is a delta, not an axis, so
	 *  a dead zone there would eat slow glances - it skips ApplyLookDeadZone. */
	UPROPERTY(EditDefaultsOnly, Category = "ApexDrive|Vehicle|Input", meta = (ClampMin = "0.0", ClampMax = "0.5"))
	float LookDeadZone = 0.15f;

	/** Multiplier for the look axis after the dead zone (camera orbit rate). */
	UPROPERTY(EditDefaultsOnly, Category = "ApexDrive|Vehicle|Input", meta = (ClampMin = "0.1", ClampMax = "3.0"))
	float LookSensitivity = 1.0f;

	// --- State ----------------------------------------------------------------
	UPROPERTY(VisibleInstanceOnly, Category = "ApexDrive|Vehicle|Input")
	FADVehicleInputState RawInput;

	UPROPERTY()
	TWeakObjectPtr<UEnhancedInputComponent> BoundInputComponent = nullptr;

	/** Cached possessing controller; UnPossessed() fires after Controller is nulled, so removal needs this. */
	TWeakObjectPtr<APlayerController> BoundPlayerController = nullptr;

	bool bInputEnabled = false;
};
