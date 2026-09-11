# ApexDrive — Handling Profiles & Responsibility Split (Step 3)

## 1. The three baseline profiles

Create one data asset per profile (`Content/Core/Data/DA_Vehicle_Sedan`,
`DA_Vehicle_Sports`, `DA_Vehicle_Muscle`), all of class `ADVehicleDataAsset`.
Suggested starting values (tune on the test track, then record changes here):

| Field | Sedan | Sports | Muscle |
|---|---|---|---|
| VehicleType | Sedan | Sports | Muscle |
| VehicleMass (kg) | 1500 | 1300 | 1700 |
| CenterOfMassOffset | (0,0,0) | (0,0,-5) | (0,0,5) |
| EngineTorque | 400 | 550 | 650 |
| MaxRPM | 6000 | 7500 | 6000 |
| GearRatios | 6-speed default | 6-speed (shorter 1st) | 6-speed (taller 1st) |
| DriveType | FrontWheelDrive | RearWheelDrive | RearWheelDrive |
| MaxSteeringAngle | 35 | 33 | 32 |
| SteeringResponseSpeed | 4.0 | 6.0 | 3.0 |
| SteeringReturnSpeed | 7.0 | 9.0 | 5.5 |
| SteeringCurveHighSpeedFraction | 0.40 | 0.35 | 0.30 |
| BrakeStrength | 2.0 | 2.5 | 2.0 |
| HandbrakeStrength / RearBias | 3.0 / 1.0 | 3.5 / 1.0 | 4.0 / 1.0 |
| TractionControl | on, 0.6 | on, 0.35 | **off** (slide-friendly) |
| ABS | on, 0.6 | on, 0.5 | on, 0.4 |
| StabilityAssist | on, 0.6, yaw 1.4 | on, 0.4, yaw 1.8 | on, 0.3, yaw 2.2 |
| MaxSpeedKMH | 170 | 240 | 220 |
| EngineBraking | 0.15 | 0.18 | 0.10 |

Design intent: Sedan forgives, Sports responds, Muscle slides. The muscle car's
TC-off + low steering assist + rear bias is what makes oversteer easy and
recoverable with throttle/counter-steer, not with computer help.

## 2. Who controls what (C++ vs Chaos)

**ApexDrive C++ (this project):**
- `VehicleMass`, `CenterOfMassOffset` -> applied to `UChaosVehicleMovementComponent::Mass`
  / `CenterOfMassOverride` (+`bEnableCenterOfMassOverride`) on BeginPlay.
- `EngineBraking` -> `IdleBrakeInput` on BeginPlay.
- Steering: speed-sensitive availability curve + response/return smoothing
  (`UADVehicleHandlingComponent::ComputeSteering`) -> `SetSteeringInput`.
- Traction control / ABS / stability assist: input shaping driven by
  `GetWheelState` slip/skid data and yaw rate (assists are `b*Enabled` gated).
- Max speed limiter (throttle clamp at `MaxSpeedKMH`).
- Reverse/brake mode state machine (S = brake, then reverse when slow).
- Gear-change/RPM *queries* (`GetCurrentGear`, `GetEngineRotationSpeed`) for
  telemetry/debug only.

**Chaos Vehicles (configured in the vehicle Blueprint, values mirrored from
the data asset by the designer):**
- `EngineSetup`: PeakTorque/EngineTorque, MaxRPM, IdleRPM — the actual
  torque curve and rev limit are Chaos's simulation.
- `TransmissionSetup`: gear ratios, final drive, shift speed, automatic
  shifting internals (`TransmissionType` selects the BP config variant).
- `SteeringSetup`: MaxSteeringAngle (our commanded -1..1 is scaled by Chaos).
- `DifferentialSetup`: must match `DriveType` (FWD/RWD/AWD split).
- `WheelSetups`: per-wheel radius, suspension (stiffness/damping/travel —
  from `SuspensionStiffness/Damping/Travel`), tire friction (lateral/forward
  grip shape from `ForwardGrip`/`LateralGrip`), handbrake effect per axle.
- `DragCoefficient`, `DownforceCoefficient` (stability at speed).

**Contract:** the data asset is the single source of truth for *values*; the
Blueprint is the single place Chaos *receives* them. Never hardcode a handling
number in C++, never type a number into the BP that contradicts the data asset.

## 3. Verified-API limitations (honest notes)

- The nested Chaos config struct member names (`VehicleEngineConfig`,
  `VehicleTransmissionConfig`, `VehicleSteeringConfig`) could not be verified
  from accessible 5.3 sources in this environment. Therefore **C++ never
  writes into them**; they are Blueprint-configured. When a verification pass
  is possible (engine source on a dev machine), a follow-up can push data-asset
  values into the movement component at BeginPlay.
- ABS/TC/stability are **input-shaping assists** (reduce throttle/brake demand,
  add counter-steer), not wheel-level brake-pressure control. Chaos does not
  expose per-wheel brake torque control through the documented pawn-level API;
  this is the safest compatible approach and is standard for arcade-style
  stability systems.
- Wheel slip/skid data comes from `GetWheelState` (contact, slip magnitude,
  skid magnitude per wheel). Surface type is available per wheel as a physical
  material in the same state; it is not surfaced in the debug line yet (road
  surfaces with distinct physical materials arrive with real track content).
