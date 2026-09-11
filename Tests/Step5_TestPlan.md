# Step 5 Test Plan — Look-Input Camera Orbit & Camera Mode Persistence

Manual procedure for `Map_TestTrack` with `BP_TestVehicle` (camera data asset
assigned per `Documentation/Presentation/CameraSystem.md` §3). Set Project
Settings → ApexDrive → **Show Debug Overlays** = true for [DBG] checks.

Preconditions: Step 4 test plan passes (camera modes, feedback, reset).

| # | Check | Procedure | Pass criteria |
|---|---|---|---|
| 1 | Mouse orbit | Drive, hold mouse left/right | Chase camera orbits around the car at the data-asset yaw rate; no snap, no gimbal flip |
| 2 | Mouse orbit pitch | Drive, drag mouse up/down | Camera pitches up/down, clamped at `MaxOrbitPitch` (±25° default) |
| 3 | Right-stick orbit | Drive with gamepad, deflect right stick | Same orbit behavior; no drift when the stick sits inside the dead zone |
| 4 | Orbit clamp | Orbit continuously in one direction | Yaw stops at ±`MaxOrbitYaw` (±90° default) and stays there while held |
| 5 | Follow underneath | Orbit left, then drive a hard right turn | Car visibly turns under the camera (velocity follow stays active behind the orbit) |
| 6 | Return to follow | Release look, wait ~0.75 s | Orbit holds for `LookReturnDelay`, then eases back to the automatic chase (no snap) |
| 7 | Immediate re-orbit | Release look, then immediately look again | Orbit resumes from its current offset; hold timer resets |
| 8 | Fixed modes ignore look | V ×2 to Hood, move mouse / stick | No camera movement from look input in Hood/Bumper/FirstPerson |
| 9 | Kill switch (per-vehicle) | Set `LookOrbitStrength = 0` on `DA_Camera_Default`, PIE | Look input does nothing; camera still follows normally |
| 10 | Mode persistence | Cycle to CloseChase, exit PIE, relaunch, possess | Camera starts in CloseChase; Output Log shows `Camera mode restored from player settings` |
| 11 | Persistence file | Check `Saved/Config/WindowsEditor/GameUserSettings.ini` | `VehicleCameraMode` under `[/Script/ApexDrive.ADGameUserSettings]` matches the last selected mode |
| 12 | Stale value rejection | Hand-edit the ini to `VehicleCameraMode=200`, PIE | Warning logged; camera falls back to ThirdPerson without errors |
| 13 | Reset clears orbit | Orbit far off-center, press R | Camera snaps back to the follow camera with the orbit zeroed |
| 14 | Unpossess clears input | Orbit while driving, press E (exit), re-possess | No residual orbit motion after re-possession; look only works while driving |
| 15 | Transition + orbit | Orbit while pressing V | Mode transition blends cleanly; orbit state carries over without a fight |
| 16 | Performance @ 60 FPS | Stat FPS during orbiting + returning | No frame-time regression vs Step 4 (orbit is a few float ops per frame) |
| 17 | Accessibility combo | Set both `bEnableCameraMotionEffects = false` and look orbit on | Orbit works; tilt/shake stays disabled (independent switches) |

## Automated checks (runnable in editor)

```bat
Rem UnrealEditor-Cmd.exe <project> -ExecCmds="Automation RunTests ApexDrive.Camera" -unattended -nopause -nosplash
```

- `ApexDrive.Camera.LookOrbit.IntegrateAndClamp` — orbit integration + clamps
- `ApexDrive.Camera.LookOrbit.ReturnsToFollowCamera` — hold delay + return blend
- `ApexDrive.Camera.LookOrbit.KillSwitchAndFixedModes` — kill switch + fixed modes
- `ApexDrive.Camera.LookOrbitState.Reset` — orbit state contract
- `ApexDrive.Camera.GameUserSettings.ValidateAndPersist` — settings validation

Plus Step 2–4 regressions (`ApexDrive.Vehicle.*`, `ApexDrive.Handling.*`).

## Known limitations in Step 5

- Orbit input is processed while driving only (it is bound inside the vehicle
  IMC); there is no walk/look mode to reconcile yet.
- The restored mode applies at `Configure()` (BeginPlay); a runtime settings
  UI can use `SetCameraMode` instead.
- Persistence is immediate (write per mode change); batching writes belongs
  to the future settings-UI step if profile churn becomes visible.
