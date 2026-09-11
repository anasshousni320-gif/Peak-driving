# ApexDrive — Step 2 Test Plan

Scope: input system + base vehicle framework. Run after the C++ compiles and
`BP_TestVehicle` exists (setup: `Documentation/VehicleHandling/BPTestVehicleSetup.md`).

## A. Automated tests (run first)

Open the editor → **Window → Test Automation** → filter `ApexDrive` → run all.
Expected: 3 passed, 0 failed.

| Test | Verifies |
|---|---|
| `ApexDrive.Vehicle.FADVehicleInputState Clamps Values` | Out-of-range throttle/brake/steering/look clamp to contract ranges; in-range values pass through |
| `ApexDrive.Vehicle Input Reset And Data Asset Defaults` | `Reset()` zeroes state; data asset CDO defaults sane (mass, angles, response speeds) |
| `ApexDrive.Vehicle Input Component Dead Zone` | Dead zone cuts values ≤ 0.15 and rescales beyond, symmetric on the negative side |

Command-line alternative (editor binary):
```bat
UnrealEditor-Cmd.exe "%CD%\ApexDrive.uproject" -ExecCmds="Automation RunTests ApexDrive; Quit" -unattended -nopause -nosplash
```

## B. Manual procedure (the 12 Step 2 checks)

PIE = Play In Editor. Debug overlay: Project Settings → Game → ApexDrive →
**Show Debug Overlays = true** (then PIE shows the `[ApexDrive]` line top-left).

| # | Check | Steps | Pass criteria |
|---|---|---|---|
| 1 | Project compiles | Build ApexDriveEditor + ApexDrive (Development) | 0 errors, module loads (`module started` in log) |
| 2 | Enhanced Input enabled | Edit → Plugins | Enhanced Input + Chaos Vehicles checked |
| 3 | Player can possess BP_TestVehicle | PIE on L_TestTrack | Log: `player controller possessed vehicle ...`; you control the car |
| 4 | Throttle received | Hold W | Overlay Throttle → 1.0; car accelerates forward |
| 5 | Brake received | While moving, hold S | Overlay Brake → 1.0; car slows (then reverses if `bReverseAsBrake`) |
| 6 | Steering received | Hold A / D | Overlay Steering → -1 / +1; car turns |
| 7 | Handbrake received | Tap/hold Space | Overlay HB toggles 1 while held, 0 on release |
| 8 | Input clears after unpossession | Press E | Log: `unpossessed; input cleared`; overlay Throttle/Brake/Steering = 0; car stops receiving input |
| 9 | Telemetry reports speed | Drive, then read overlay Speed/Fwd | Values change with motion; km/h plausible (≈ x1.6 of mph); Fwd negative reversing |
| 10 | Data asset loads correctly | Log at vehicle BeginPlay | `Vehicle BP_TestVehicle_C_... ready (data: Test Car).` |
| 11 | No vehicle input code in player controller | Code review `ADPlayerController.cpp` | Only possess/exit calls + exit relay; zero input bindings/physics |
| 12 | No traffic/mission/police/UI systems | Inspect Source/ and Content/ | No such classes/assets exist |

## C. Regression guards (quick)

- Re-run test A after any input-component change (dead zone math is easy to break).
- Possess → E → possess again: second possession must re-bind (if input is dead
  after re-possess, the IMC add path broke).
- Two `BP_TestVehicle`s in the level, possess each in turn: overlay lines must
  not overwrite each other (per-vehicle debug keys) and inputs must not leak
  between vehicles.

## D. Known limitations at this step (not bugs)

- No camera: default view may sit inside the mesh. Camera system is a future step.
- Horn/camera actions log only — they are extension points by design.
- Handling feel (steering angle, brakes, suspension, gears) is default Chaos;
  tuning is the next step's scope.
