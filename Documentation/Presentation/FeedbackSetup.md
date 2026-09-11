# Controller Feedback Setup (Step 4)

`UADVehicleFeedbackComponent` implements vibration through the verified UE 5.3
asset-based API: `APlayerController::ClientPlayForceFeedback(UForceFeedbackEffect*,
IntensityScale, bLooping, Tag)` + `ClientStopForceFeedback`. No platform-specific
motor code exists anywhere in the project; the abstraction boundary is the
`UForceFeedbackEffect` asset, which Epic's input system maps to whatever the
active device supports (gamepad, wheel if it exposes force feedback).

## 1. Manual asset creation (editor)

`Content/Presentation/Feedback/`:

1. **Force Feedback Effect** `FFE_VehicleContinuous` — a looping-capable
   curve strip (low-amplitude base; the C++ intensity scale does the work).
2. **Force Feedback Effect** `FFE_VehiclePulse` — a short 0.1–0.15 s burst.
3. (Optional) **Force Feedback Attenuation** for radius/mixing control.

## 2. Data asset + wiring

1. `Content/Presentation/Feedback/` → **Data Asset** →
   `UADVehicleFeedbackDataAsset` → `DA_Feedback_Default`
   (fields: engine rumble max/frequency, gear/collision/landing strengths,
   slip + braking strengths, `MaxContinuousVibration` cap, smoothing).
2. `BP_TestVehicle` → `VehicleFeedbackComponent`:
   - **FeedbackData** = `DA_Feedback_Default`
   - **ContinuousEffect** = `FFE_VehicleContinuous`
   - **PulseEffect** = `FFE_VehiclePulse`

## 3. Event map

| Event | Kind | Source |
|---|---|---|
| Engine rumble | continuous (RPM-scaled, capped) | tick |
| Tire slip | continuous (slip-scaled) | handling debug snapshot |
| Braking | continuous (brake-scaled) | input component |
| Gear shift | pulse | `AADVehicle` relay |
| Collision | pulse (impact-scaled) | `AADVehicle::OnImpact` |
| Landing | pulse (down-speed-scaled) | wheel-contact → airborne detection |

Continuous effects are refired only when the target scale changes by > 0.05
(churn guard) — never per frame.

## 4. Limits & accessibility

- All scales clamp to 0..1; combined continuous output is capped by
  `MaxContinuousVibration`.
- Global kill switch: Project Settings → Game → ApexDrive →
  **Enable Controller Vibration** = false
  (`UADDeveloperSettings::bEnableControllerVibration`).

## 5. Known limitation (documented, deliberate)

Per-motor intensity control (distinct left/right rumble, trigger motors on
Xbox/DualSense via raw device output) is **not** available through the
`ClientPlayForceFeedback` asset path in UE 5.3 and would require platform
input-device extensions (`IInputDevice` force-feedback channels). The current
design intentionally stops at the portable asset path; if per-motor control
becomes a requirement, add a `UADForceFeedbackDeviceInterface` behind the same
`PlayPulse`/`PlayContinuous` entry points — call sites will not change.
