# BP_TestVehicle — Editor Setup Wizard (Step 2)

Step-by-step creation of the drivable test vehicle. Time: ~20 minutes.
Everything here happens in the Unreal Editor; the C++ side already exists
(`AADVehicle`, `UADVehicleInputComponent`, `UADVehicleTelemetryComponent`,
`UADVehicleDataAsset`).

> Do this once after the project compiles. If the C++ classes don't appear in
> step 2, the build didn't succeed — compile first (see README).

## Step 0 — Prerequisites check

- Project opens on UE 5.3 with no errors.
- Edit → Plugins: **Enhanced Input** and **Chaos Vehicles** both enabled
  (they already are via `ApexDrive.uproject`; this is the verification).
- Window → Output Log shows `LogApexDrive: ApexDrive module started.`

## Step 1 — Create the data asset

1. Content Browser → navigate to `Content/Core/Data/`.
2. Right-click → **Miscellaneous → Data Asset**.
3. Pick class **`ADVehicleDataAsset`** → name it `DA_Vehicle_TestCar`.
4. Double-click to open and set:
   - Display Name: `Test Car`
   - Vehicle Type: `Sports`
   - Vehicle Mass: `1500`
   - Input Response Speed: `6`, Steering Response Speed: `4` (defaults fine)
   - Max Steering Angle / Brake/Handbrake Strength: leave defaults — these are
     temporary fields; the Chaos setup in step 3 is what actually drives now.
5. Save.

## Step 2 — Create BP_TestVehicle

1. Content Browser → `Content/Vehicles/` → right-click → **Blueprint Class**.
2. In the parent-class picker, expand **All Classes** and search for
   **`ADVehicle`** (it is `Abstract`, so it appears only under All Classes).
   Select it → name the blueprint `BP_TestVehicle`.
3. Open `BP_TestVehicle` → Viewport → the components panel already shows
   `VehicleInputComponent` and `VehicleTelemetryComponent` (created in C++).
4. Assign **Vehicle Data** (Class Defaults → ApexDrive|Vehicle) =
   `DA_Vehicle_TestCar`.

## Step 3 — Minimal Chaos vehicle setup (placeholder mesh)

BP_TestVehicle must have a skeletal mesh + physics asset, or Chaos cannot
simulate it. Placeholder-grade setup:

1. **Mesh**: select the inherited `Mesh` (SkeletalMeshComponent). Assign any
   placeholder skeletal mesh with a physics asset:
   - Fastest option: Content Browser → Add → **Content Pack** (or Quixel) →
     any vehicle/skeletal prop, or `Engine Content → Vehicles` if using a
     template import. No art quality required.
   - If you have no skeletal mesh at all: import any FBX as skeletal with
     "Create Physics Asset" ticked (a single-body physics asset is enough).
2. **Movement component**: select `VehicleMovement` (the Chaos movement
   component inherited from `AWheeledVehiclePawn`) and set:
   - `bReverseAsBrake = true` (S becomes brake-then-reverse, arcade-friendly)
   - Wheel Setup: **4 wheel entries** (FrontLeft, FrontRight, RearLeft,
     RearRight). Per wheel: BoneName = the matching bone in your physics
     asset/skeleton, bSteering = true for the two front wheels, and default
     suspension/tire values (they are Step 3 tuning targets, not today).
   - Engine Setup: leave defaults (same note).
   - Mass: leave at default — `AADVehicle::BeginPlay` overwrites it from the
     data asset at runtime.
3. Compile + Save the Blueprint.

## Step 4 — Create the input assets

In `Content/Vehicles/Input/` (folder already exists):

1. Nine **Input Actions** (right-click → Input → Input Action):

   | Asset | Value Type |
   |---|---|
   | `IA_VehicleThrottle` | Axis1D (float) |
   | `IA_VehicleBrake` | Axis1D (float) |
   | `IA_VehicleSteering` | Axis1D (float) |
   | `IA_VehicleHandbrake` | Digital (bool) |
   | `IA_VehicleLook` | Axis2D (Vector2D) |
   | `IA_VehicleCamera` | Digital (bool) |
   | `IA_VehicleExit` | Digital (bool) |
   | `IA_VehicleHorn` | Digital (bool) |
   | `IA_VehicleReset` | Digital (bool) |

2. One **Input Mapping Context**: `IMC_Vehicle`. Bind keys per the tables in
   `Documentation/VehicleHandling/InputMapping.md` (W/S/A/D/Space/Mouse/V/E/H
   + gamepad triggers/stick/buttons). Remember the Negate modifier on the A
   binding and the Swizzle on the gamepad left stick.

## Step 5 — Wire inputs into BP_TestVehicle

Open `BP_TestVehicle` → select `VehicleInputComponent` → Details:

- Vehicle Mapping Context → `IMC_Vehicle`
- Throttle Action → `IA_VehicleThrottle`
- Brake Action → `IA_VehicleBrake`
- Steering Action → `IA_VehicleSteering`
- Handbrake Action → `IA_VehicleHandbrake`
- Look Action → `IA_VehicleLook`
- Camera Action → `IA_VehicleCamera`
- Exit Action → `IA_VehicleExit`
- Horn Action → `IA_VehicleHorn`
- Reset Action → `IA_VehicleReset` (development key R)

(Dead Zone 0.15 and Steering Sensitivity 1.0 are fine as defaults.)

## Step 6 — Test map + possession

1. File → New Level → **Basic** → save as `L_TestTrack` in
   `Content/Maps/TestTrack/` (folder exists).
2. (Optional, World Partition prep) World Settings → enable World Partition,
   cell size 512 — recommended now so the map never needs converting later.
3. Drag `BP_TestVehicle` into the level; place a **Player Start** nearby.
4. Level Blueprint → Event BeginPlay:
   `Get Player Controller` → `Cast To AADPlayerController` →
   `PossessVehicle` with a **reference to BP_TestVehicle**
   (drag the vehicle actor from the level into the graph while holding a
   reference, or use Get Actor of Class).
5. Uncomment the two map lines in `Config/DefaultEngine.ini`:
   ```ini
   EditorStartupMap=/Game/Maps/TestTrack/L_TestTrack.L_TestTrack
   GameDefaultMap=/Game/Maps/TestTrack/L_TestTrack.L_TestTrack
   ```
6. PIE. You should own the car: W/S/A/D/Space drive it, E exits, V/H log
   camera/horn requests, and Output Log shows
   `player controller possessed vehicle BP_TestVehicle_...`.

## Troubleshooting

| Symptom | Cause / fix |
|---|---|
| Vehicle doesn't move | No physics asset on the mesh, or Wheel Setup missing/empty |
| Inputs dead | IMC/actions not assigned on VehicleInputComponent, or context priority overwritten elsewhere |
| Camera stuck inside mesh | Expected — no camera system yet (Step 3/4 candidate); use debug flight camera for now |
| `no Chaos movement component` warning in log | VehicleMovement subobject was replaced/deleted in the BP |
