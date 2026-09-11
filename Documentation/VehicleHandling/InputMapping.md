# ApexDrive — Vehicle Input Mapping (Steps 2 & 5)

Authority for all vehicle input assets and bindings. C++ collects input; this
document is how the designer-side assets are created and wired.

## 1. Asset inventory (created manually in the editor)

C++ never creates input assets. Create these under `Content/Vehicles/Input/`
(create the folder; it is the vehicle feature's input home):

| Asset | Type | Value type (in the Input Action) | Notes |
|---|---|---|---|
| `IA_VehicleThrottle` | Input Action | Axis1D (float) | 0..1 |
| `IA_VehicleBrake` | Input Action | Axis1D (float) | 0..1 |
| `IA_VehicleSteering` | Input Action | Axis1D (float) | -1..1 |
| `IA_VehicleHandbrake` | Input Action | Digital (bool) | pressed / released |
| `IA_VehicleLook` | Input Action | Axis2D (Vector2D) | camera look delta; orbits the chase camera (Step 5) |
| `IA_VehicleCamera` | Input Action | Digital (bool) | change camera |
| `IA_VehicleExit` | Input Action | Digital (bool) | exit vehicle |
| `IA_VehicleHorn` | Input Action | Digital (bool) | horn |
| `IA_VehicleReset` | Input Action | Digital (bool) | development reset (R) |
| `IMC_Vehicle` | Input Mapping Context | — | maps keys to the actions above |

Naming matches `Documentation/Architecture/CodingStandards.md` (`IA_`/`IMC_`).

## 2. Keyboard bindings (inside IMC_Vehicle)

| Key | Input Action | Modifiers |
|---|---|---|
| W | IA_VehicleThrottle | — |
| S | IA_VehicleBrake | — |
| A | IA_VehicleSteering | Negate (to -1) |
| D | IA_VehicleSteering | — (+1) |
| Space | IA_VehicleHandbrake | — |
| Mouse XY (2D) | IA_VehicleLook | — |
| V | IA_VehicleCamera | — |
| E | IA_VehicleExit | — |
| H | IA_VehicleHorn | — |
| R | IA_VehicleReset | — | development only |

W and S stay separate actions even though both are 0..1 — the internal
`FADVehicleInputState` keeps Throttle and Brake independent so a wheel-pedal
controller works later without re-plumbing.

## 3. Gamepad bindings (inside IMC_Vehicle)

| Control | Input Action | Modifiers |
|---|---|---|
| Right Trigger | IA_VehicleThrottle | — |
| Left Trigger | IA_VehicleBrake | — |
| Left Stick 2D (X used) | IA_VehicleSteering | Swizzle (YXZ) |
| South face button | IA_VehicleHandbrake | — |
| Right Stick 2D | IA_VehicleLook | — |
| Right Shoulder | IA_VehicleCamera | — |
| West face button | IA_VehicleExit | — |
| Left Shoulder | IA_VehicleHorn | — |

## 4. Dead zones, sensitivity, smoothing

Three layers; do not stack redundant ones:

1. **Hardware dead zone** — C++ (`UADVehicleInputComponent::DeadZone`, default
   0.15, rescaling past the dead zone). Applies to analog axes only.
2. **Asset modifiers** — optionally add a `Dead Zone` modifier inside
   IA_VehicleSteering for per-action tuning. If you do, lower the C++ default
   so they don't compound.
3. **Response smoothing** — C++ `FInterpTo` in `AADVehicle::Tick`, rates from
   the vehicle's data asset (`InputResponseSpeed`, `SteeringResponseSpeed`).
   This is the "input smoothing setting" — per-vehicle, designer-tunable.

Steering sensitivity: `UADVehicleInputComponent::SteeringSensitivity`
(default 1.0) multiplies the dead-zoned axis; per-vehicle feel comes from
`SteeringResponseSpeed`, not from sensitivity.

### Look input (Step 5)

`IA_VehicleLook` has its own dead zone and sensitivity on the input
component: `LookDeadZone` (default 0.15) and `LookSensitivity` (default
1.0). Only the analog right stick is dead-zoned — mouse deltas pass
through unscaled by the dead zone (a dead zone would eat slow glances),
but both axes are multiplied by `LookSensitivity`.

The processed axis is broadcast on `UADVehicleInputComponent::OnLookInput`
(Triggered and Completed-with-zero) and consumed exclusively by the
vehicle camera component (chase-cam look orbit —
`Documentation/Presentation/CameraSystem.md` §2a). The movement pipeline
never reads look input.

## 5. Wiring checklist (editor)

1. Create the 8 IA_ assets + IMC_Vehicle per tables above under
   `Content/Vehicles/Input/`.
2. Open `BP_TestVehicle` → select the `VehicleInputComponent` → assign
   `IMC_Vehicle` to **Vehicle Mapping Context** and all 8 actions to the
   matching fields (Throttle Action, Brake Action, …).
3. Assign a `DA_Vehicle_TestCar` data asset (created from
   `UADVehicleDataAsset`) to the pawn's **Vehicle Data**.
4. In the test map Level Blueprint: on Event BeginPlay →
   `Get Player Controller` → Cast to `AADPlayerController` →
   `PossessVehicle(BP_TestVehicle reference)` (get the vehicle from
   Class → Get Actor of Class, or drag a reference into the level).
5. PIE: drive with WASD/Space; press E to exit (possession ends, input
   clears, IMC removed); V/H fire the camera/horn extension points (logged).

## 6. Defaults to verify after wiring

- Enhanced Input context shows `IMC_Vehicle` added on possess (Output Log:
  `ApexDrive: player controller possessed vehicle ...`).
- On unpossess: `Vehicle ... unpossessed; input cleared.` and the debug
  overlay (if enabled in Project Settings → Game → ApexDrive → Show Debug
  Overlays) shows Throttle/Brake/Steering decaying to zero.
