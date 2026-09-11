# Step 4 Test Plan — Camera & Driving Feedback

Manual procedure for `Map_TestTrack` with `BP_TestVehicle` (data assets
assigned per the Presentation docs). Set Project Settings → ApexDrive →
**Show Debug Overlays** = true for checks marked [DBG].

Preconditions: Step 3 test plan passes (driving, reset, gears).

| # | Check | Procedure | Pass criteria |
|---|---|---|---|
| 1 | Third-person follow | Drive straight, then hard corners | Camera follows smoothly; car visibly swings under velocity-based yaw; no snapping |
| 2 | Acceleration response | Full throttle from standstill | Slight nose-up tilt + FOV widening; smooth, no jitter |
| 3 | Braking response | Accelerate, then full brake | Nose-down tilt; FOV returns toward base; smooth |
| 4 | Sharp turns | Slalom + hairpin | Small steering roll tilt; camera never oscillates; recovers to velocity direction |
| 5 | Camera collision | Drive toward a wall, reverse camera into it | Arm shortens (min `MinCameraDistance`), no wall clipping, smooth recovery |
| 6 | Roll-over behavior | Use ramp/hairpin to tip the vehicle | Camera keeps horizon (no inherit-roll), does not flip with the car |
| 7 | Mode switching | Press V repeatedly (5 modes) | Cycles ThirdPerson → CloseChase → Hood → Bumper → FirstPerson; blends are smooth (~0.4 s) |
| 8 | First-person placeholder | V ×4 to FirstPerson | Valid cockpit-area view using placeholder offset; no interior geometry required |
| 9 | Engine audio | Assign `DA_Audio_Default`; idle + accelerate | Pitch rises with RPM, volume with throttle; loops never restart audibly |
| 10 | Tire-slip audio | Full-throttle launch / handbrake turns | Slip one-shot fires near threshold, retrigger respects cooldown (no machine-gun) |
| 11 | Brake/handbrake audio | Press S / Space | One-shot per press (rising edge); handbrake also triggers feedback pulse |
| 12 | Collision audio | Hit a wall at ~40 km/h | Collision one-shot plays; volume/scale scales with impact |
| 13 | Tire smoke | Launch hard, drift | Smoke emitters activate above slip threshold, deactivate when grip returns |
| 14 | Brake lights | Hold brake | Brake glow light ramps; reverse light only in reverse mode |
| 15 | High-speed feedback | Reach top speed on straight | Mild shake above threshold, FOV at max; not nauseating |
| 16 | Controller vibration | Continuous engine rumble + events | Rumble follows RPM; pulses on gear shift/collision/landing; never exceeds cap |
| 17 | Disable camera shake | Project Settings → ApexDrive → Enable Camera Motion Effects = false | No tilt/shake; camera still follows and transitions |
| 18 | Disable vibration | Enable Controller Vibration = false | No force feedback of any kind; debug intensities still report |
| 19 | Performance @ 60 FPS | Stat FPS + Stat Unit on the full track loop | Solid 60 FPS; game thread not dominated by presentation components |
| 20 | Map restart | Esc → quit to editor → replay 3× | No errors/warnings in Output Log; pools and loops recreate cleanly |

## Automated checks (runnable in editor)

```bat
Rem Existing + new automation tests:
Rem   UnrealEditor-Cmd.exe <project> -ExecCmds="Automation RunTests ApexDrive.Vehicle" -unattended -nopause -nosplash
```

- `ApexDrive.Vehicle.InputState` — input struct clamping (Step 2 regression)
- `ApexDrive.Vehicle.DataAsset` — data asset defaults (Step 2 regression)
- `ApexDrive.Handling.Steering` — speed-sensitive steering (Step 3 regression)
- `ApexDrive.Handling.Assists` — TC/ABS shaping (Step 3 regression)

Camera/audio/VFX/feedback are editor-asset-driven; manual checks above are the
practical gate (consistent with Steps 2–3 policy).

## Known limitations in Step 4

- No look-input consumption yet: `IA_VehicleLook` still feeds state no camera
  reads — the look orbit is the first Step 5 candidate.
- Camera mode persistence ("stored in player settings later") is deferred to
  the save/settings system.
- Audio uses placeholder cues; reverse/tire-roll loops are wired extension
  points, not active features.
