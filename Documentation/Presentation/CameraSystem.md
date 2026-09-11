# Vehicle Camera System (Steps 4–5)

Authority for the camera architecture. C++ implements the camera; this document
is how it is configured and extended.

## 1. Architecture

```
AADVehicle (physics + input; NO camera logic)
   └── UADVehicleCameraComponent          Source/ApexDrive/Presentation/
         ├── SpringArm (created at runtime, "ADVehicleSpringArm")
         │     └── UCameraComponent        ("ADVehicleCamera")
         ├── UADVehicleCameraDataAsset     per-vehicle tuning (DA_Camera_*)
         └── reads: vehicle pose/speed + FADVehicleInputState only
```

Rules enforced by the design:

- The pawn never positions a camera; it only calls `CycleCameraMode()` /
  `SetCameraMode()`, `ApplyLookInput()`, `OnImpact()`, and `OnVehicleReset()`
  (relays).
- The component never writes vehicle state. It reads
  `GetVehicleSpeed()`, `GetVelocity()`, and the input component.
- All numbers live in `UADVehicleCameraDataAsset`
  (`Source/ApexDrive/Presentation/ADVehicleCameraDataAsset.h`).
- The *player's* last camera mode persists in `UADGameUserSettings`
  (`Core/ADGameUserSettings.h`, `GameUserSettings.ini`) — it is a player
  preference, not per-vehicle configuration.

## 2. Modes

`EADVehicleCameraMode` (ADCameraTypes.h): `ThirdPerson`, `CloseChase`,
`Hood`, `Bumper`, `FirstPerson`. Press **V** (or Right Shoulder) to cycle;
transitions blend arm length + offset over `TransitionDuration` seconds.

| Mode | Arm | Offset source | Notes |
|---|---|---|---|
| ThirdPerson | `CameraDistance` | height/side offset + look-ahead | velocity-following yaw, look orbit, collision probe |
| CloseChase | `CloseChaseDistance` | 0.85x height + look-ahead | tighter framing, same logic |
| Hood | 0 | `HoodCameraOffset` | fixed to vehicle, no probe, no orbit |
| Bumper | 0 | `BumperCameraOffset` | fixed, lowest pitch, no orbit |
| FirstPerson | 0 | `FirstPersonInteriorOffset` | placeholder interior OK, no orbit |

## 2a. Look orbit (Step 5)

While driving, `IA_VehicleLook` (mouse XY / right stick) orbits the chase
 cam around the vehicle. Data path:

```
IA_VehicleLook -> UADVehicleInputComponent::OnLookInput (dead zone + sensitivity)
  -> AADVehicle::HandleLookInput (relay)
  -> UADVehicleCameraComponent::ApplyLookInput (accumulate until tick)
  -> UpdateLookOrbit (integrate -> clamp -> hold -> auto-return)
  -> arm RelativeRotation = chase pitch + OrbitPitch, vehicle-relative yaw + SmoothedYaw (incl. OrbitYaw)
```

Behavior (all values in the `Camera|Look` section of the data asset):

- Orbit applies **only** to chase modes (`ThirdPerson`, `CloseChase`);
  fixed modes ignore look input.
- The orbit rides **on top of** the automatic velocity-following yaw:
  follow lag keeps running underneath, so releasing look returns to the
  normal chase smoothly (no fight between the two systems).
- Yaw/pitch clamp at `MaxOrbitYaw` (default ±90°) / `MaxOrbitPitch`
  (default ±25°); rates are `LookYawRate`/`LookPitchRate` per second at
  full deflection.
- After the input releases, the orbit holds for `LookReturnDelay`
  (0.75 s), then blends back with `LookReturnSpeed` (4.0).
- Kill switch: `LookOrbitStrength = 0` in the data asset disables the
  feature entirely (per-vehicle; distinct from the global accessibility
  motion-effects switch, which still applies to tilt/shake).
- The development reset (R) snaps the orbit back to zero.

## 2b. Camera mode persistence (Step 5)

The last selected mode is stored in `UADGameUserSettings.VehicleCameraMode`
and restored on the next vehicle's `Configure()`:

- Written on every mode change (`SetVehicleCameraMode` → validated uint8 →
  `ApplySettings` → `SaveSettings`, i.e. persisted immediately, not on exit).
- Restored at configure time; a value outside the known enum range (stale
  file) is rejected with a warning and the default mode is used.
- One player preference shared by all vehicles (mode is not per-vehicle).
- Fires `UADVehicleCameraComponent::OnCameraModeChanged` (mode changes and
  restores) so UI/HUD can react later.

## 3. Editor setup (manual)

1. Create a camera profile: Content Browser →
   `Content/Presentation/Cameras/` → Miscellaneous → **Data Asset** →
   `UADVehicleCameraDataAsset`. Name it `DA_Camera_Default`.
   Tune framing/FOV/tilt/shake per vehicle later (one asset per feel).
2. Open `BP_TestVehicle` → select `VehicleCameraComponent` →
   assign `DA_Camera_Default` to **CameraData**.
3. Play. The spring arm + camera are created at BeginPlay; nothing to place.

## 4. Motion feedback & accessibility

- Steering/accel/brake tilts and high-speed/collision shake are bounded by
  data-asset maxima and computed as rotational wobble in
  `ApplyFeedbackRotation()` — no engine shake assets required.
- Global kill switch: Project Settings → Game → ApexDrive →
  **Accessibility → Enable Camera Motion Effects** = false
  (`UADDeveloperSettings::bEnableCameraMotionEffects`).

## 5. Collision behavior

Chase modes run a 15 cm-radius sphere sweep (channel ECC_Camera) from the
look-at pivot to the desired camera location. On hit the arm shortens to
`hit distance − 10 cm` (floor: `MinCameraDistance`) and recovers smoothly
through position-lag interpolation — no snapping, no wall clipping.
`bInheritRoll` is false, so a rolling vehicle cannot flip the camera.

## 6. Debug

Project Settings → ApexDrive → Debug → **Show Debug Overlays** = true draws:
look-at point (yellow), camera trace (cyan), camera position (red), vehicle
forward (green), velocity (blue). The pawn's HUD line shows
mode / FOV / collision state / look-orbit yaw+pitch (and `held` while the
look action is active) when the same toggle is on.

Automation tests (world-free): `ApexDrive.Camera.*` in
`Source/ApexDrive/Tests/ApexDriveCameraTests.cpp` — orbit integration/clamp,
return-to-follow, kill switch/fixed modes, settings validation.
