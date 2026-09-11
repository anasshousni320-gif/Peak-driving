// ADVehicleInputComponent.cpp - Implementation of UADVehicleInputComponent.
// Location: Source/ApexDrive/Vehicles/ADVehicleInputComponent.cpp
#include "Vehicles/ADVehicleInputComponent.h"

#include "ApexDrive.h" // LogApexDrive
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "GameFramework/PlayerController.h"
#include "Engine/LocalPlayer.h"

UADVehicleInputComponent::UADVehicleInputComponent()
{
	// Event-driven: handlers run on input only, no ticking.
	PrimaryComponentTick.bCanEverTick = false;
}

void UADVehicleInputComponent::BeginPlay()
{
	Super::BeginPlay();

	if (const AActor* Owner = GetOwner())
	{
		UE_LOG(LogApexDrive, Verbose, TEXT("Vehicle input component initialized on %s."), *Owner->GetName());
	}
}

void UADVehicleInputComponent::SetVehicleInput(const FADVehicleInputState& NewInput)
{
	RawInput = NewInput;
	RawInput.ClampToValidRange();
}

void UADVehicleInputComponent::ResetInput()
{
	RawInput.Reset();
}

void UADVehicleInputComponent::InitializeInput(APlayerController* PlayerController, UEnhancedInputComponent* InputComponent)
{
	if (!PlayerController || !InputComponent)
	{
		UE_LOG(LogApexDrive, Warning, TEXT("Vehicle input init failed: missing controller or input component."));
		return;
	}

	BoundInputComponent = InputComponent;
	BoundPlayerController = PlayerController;

	// Bind analog actions: fire continuously while the value is active.
	InputComponent->BindAction(ThrottleAction, ETriggerEvent::Triggered, this, &UADVehicleInputComponent::OnThrottleAction);
	InputComponent->BindAction(BrakeAction, ETriggerEvent::Triggered, this, &UADVehicleInputComponent::OnBrakeAction);
	InputComponent->BindAction(SteeringAction, ETriggerEvent::Triggered, this, &UADVehicleInputComponent::OnSteeringAction);
	InputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &UADVehicleInputComponent::OnLookAction);

	// Look release (Step 5): Completed fires when the look axis returns to
	// zero - exactly the "stick centered" signal the camera orbit needs.
	InputComponent->BindAction(LookAction, ETriggerEvent::Completed, this, &UADVehicleInputComponent::OnLookAction);

	// Bind discrete actions: fire on press only.
	InputComponent->BindAction(HandbrakeAction, ETriggerEvent::Started, this, &UADVehicleInputComponent::OnHandbrakeAction);
	InputComponent->BindAction(HornAction, ETriggerEvent::Started, this, &UADVehicleInputComponent::OnHornAction);
	InputComponent->BindAction(CameraAction, ETriggerEvent::Started, this, &UADVehicleInputComponent::OnCameraToggleAction);
	InputComponent->BindAction(ExitAction, ETriggerEvent::Started, this, &UADVehicleInputComponent::OnExitVehicleAction);

	// Development reset: optional binding (asset may not exist in old BPs).
	if (ResetAction)
	{
		InputComponent->BindAction(ResetAction, ETriggerEvent::Started, this, &UADVehicleInputComponent::OnResetVehicleAction);
	}

	// Handbrake release must clear the flag (Started only fires on press).
	InputComponent->BindAction(HandbrakeAction, ETriggerEvent::Completed, this, &UADVehicleInputComponent::OnHandbrakeAction);

	// Push the mapping context onto the local player's subsystem.
	if (const ULocalPlayer* LocalPlayer = PlayerController->GetLocalPlayer())
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem =
			LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
		{
			if (VehicleMappingContext)
			{
				Subsystem->AddMappingContext(VehicleMappingContext, /*Priority*/ 0);
			}
			else
			{
				UE_LOG(LogApexDrive, Warning, TEXT("Vehicle input: no mapping context assigned on %s."), *GetOwner()->GetName());
			}
		}
	}

	bInputEnabled = true;
}

void UADVehicleInputComponent::UninitializeInput(APlayerController* PlayerController)
{
	// UnPossessed() runs after the pawn's Controller ref is nulled, so fall
	// back to the controller cached during InitializeInput when needed.
	APlayerController* PC = PlayerController ? PlayerController : BoundPlayerController.Get();
	if (PC)
	{
		if (const ULocalPlayer* LocalPlayer = PC->GetLocalPlayer())
		{
			if (UEnhancedInputLocalPlayerSubsystem* Subsystem =
				LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
			{
				if (VehicleMappingContext)
				{
					Subsystem->RemoveMappingContext(VehicleMappingContext);
				}
			}
		}
	}

	// Action bindings live on the pawn's EnhancedInputComponent, which the
	// engine clears on unpossess; the state reset is our responsibility.
	ResetInput();
	BoundInputComponent = nullptr;
	BoundPlayerController = nullptr;
	bInputEnabled = false;
}

float UADVehicleInputComponent::ApplyDeadZone(float AxisValue) const
{
	const float AbsValue = FMath::Abs(AxisValue);
	if (AbsValue <= DeadZone)
	{
		return 0.0f;
	}

	// Rescale so output spans the full -1..1 range past the dead zone.
	const float Sign = FMath::Sign(AxisValue);
	return Sign * ((AbsValue - DeadZone) / (1.0f - DeadZone));
}

float UADVehicleInputComponent::ApplyLookDeadZone(float AxisValue) const
{
	const float AbsValue = FMath::Abs(AxisValue);
	if (AbsValue <= LookDeadZone)
	{
		return 0.0f;
	}

	// Same rescaling contract as ApplyDeadZone, with the look dead zone.
	const float Sign = FMath::Sign(AxisValue);
	return Sign * ((AbsValue - LookDeadZone) / (1.0f - LookDeadZone));
}

void UADVehicleInputComponent::OnThrottleAction(const FInputActionValue& Value)
{
	RawInput.Throttle = Value.Get<float>();
	RawInput.ClampToValidRange();
}

void UADVehicleInputComponent::OnBrakeAction(const FInputActionValue& Value)
{
	RawInput.Brake = Value.Get<float>();
	RawInput.ClampToValidRange();
}

void UADVehicleInputComponent::OnSteeringAction(const FInputActionValue& Value)
{
	const float DeadZoned = ApplyDeadZone(Value.Get<float>());
	RawInput.Steering = FMath::Clamp(DeadZoned * SteeringSensitivity, -1.0f, 1.0f);
}

void UADVehicleInputComponent::OnHandbrakeAction(const FInputActionValue& Value)
{
	RawInput.bHandbrake = Value.Get<bool>();
}

void UADVehicleInputComponent::OnHornAction(const FInputActionValue& Value)
{
	RawInput.bHorn = Value.Get<bool>();
}

void UADVehicleInputComponent::OnLookAction(const FInputActionValue& Value)
{
	// Axis2D: gamepad right stick is a rate (-1..1); mouse produces deltas.
	// Only the analog stick is dead-zoned; mouse deltas are never zeroed by a
	// dead zone (a slow drag must still orbit).
	const FVector2D LookValue = Value.Get<FVector2D>();
	FVector2D Processed = LookValue;
	if (FMath::Abs(LookValue.X) > KINDA_SMALL_NUMBER || FMath::Abs(LookValue.Y) > KINDA_SMALL_NUMBER)
	{
		Processed.X = ApplyLookDeadZone(LookValue.X) * LookSensitivity;
		Processed.Y = ApplyLookDeadZone(LookValue.Y) * LookSensitivity;
	}
	RawInput.LookInput = Processed;
	RawInput.ClampToValidRange();

	// Camera consumption (Step 5): chase-cam orbit. The (0, 0) Completed
	// event releases the orbit (stops the auto-return hold timer).
	if (OnLookInput.IsBound())
	{
		OnLookInput.Broadcast(Processed);
	}
}

void UADVehicleInputComponent::OnCameraToggleAction(const FInputActionValue& /*Value*/)
{
	OnCameraAction.Broadcast();
}

void UADVehicleInputComponent::OnExitVehicleAction(const FInputActionValue& /*Value*/)
{
	OnExitAction.Broadcast();
}

void UADVehicleInputComponent::OnResetVehicleAction(const FInputActionValue& /*Value*/)
{
	OnResetAction.Broadcast();
}
