# ApexDrive — Step 3 Test Plan

Prerequisites: Step 3 code compiled; three data assets created
(`DA_Vehicle_Sedan/Sports/Muscle` per `HandlingProfiles.md`); `BP_TestVehicle`
exists; map `L_TestTrack` built per `TestTrackSpec.md`. Debug overlay: Project
Settings → Game → ApexDrive → **Show Debug Overlays**.

## Measurable baseline targets

| ID | Target |
|---|---|
| T1 | Sedan reaches ≥ 100 km/h on the 300 m lane (Sports ≥ 130, Muscle ≥ 120) |
| T2 | From 100 km/h, full brake stops the vehicle within 150 m (braking-zone boards) |
| T3 | Full-lock steering at 30 km/h turns without loss of control; at 120 km/h the steering fraction limiter prevents flip/spin |
| T4 | Slalom (6 cones / 25 m) passable at 40–60 km/h without hitting cones (Sedan) |
| T5 | Handbrake turn: from 40 km/h, handbrake + steering produces a controlled yaw, recoverable by counter-steer |
| T6 | Moderate slide (lift-off mid-corner at 80 km/h) recoverable without spin (TC/stability on) |
| T7 | No persistent physics warnings/errors in Output Log during a 10-minute session |

## Procedure (18 checks)

| # | Check | Steps | Pass criteria |
|---|---|---|---|
| 1 | Idle behavior | PIE, no input 30 s | RPM settles at ~IdleRPM; vehicle does not creep (IdleBrakeInput); no log spam |
| 2 | Forward acceleration | Hold W from start line | Smooth ramp-up, no wheel hop/flip; meets T1 |
| 3 | Reverse movement | Hold S until reverse engages, drive back 20 m | Reverse engages only when nearly stopped; `entering reverse` logged once |
| 4 | Braking from low speed | 30 km/h → full S | Predictable stop, no lockup oscillation, no instant reverse |
| 5 | Braking from high speed | 100 km/h → full S | Meets T2; ABS line shows intervention on low-grip patch |
| 6 | Steering at low speed | Figure-8 at ~15 km/h | Full angle available (steering limiter ≈ 1.0); easy parking feel |
| 7 | Steering at high speed | Wide corner at 120 km/h | Meets T3; overlay steering fraction visible in commanded value |
| 8 | Handbrake behavior | 40 km/h, Space + steering | Meets T5; rear-biased (car rotates, not stops dead) |
| 9 | Automatic shifting | Accelerate through all gears | Gear log shows 1→6 ascending; shifts at ~ShiftUpRPMFraction; no hunting |
| 10 | Engine braking | 80 km/h, release all input | Decelerates gradually (IdleBrakeInput), no free-roll forever |
| 11 | Traction control | Muscle (TC off) vs Sedan (TC on): full throttle from standstill on PM_Paint | Sedan: slip stays ≤ threshold, TC line active; Muscle: wheelspin allowed |
| 12 | ABS | 100 km/h full brake onto PM_Paint | ABS intervention visible; vehicle remains steerable during stop |
| 13 | Stability assistance | 80 km/h lift-off mid corner | Meets T6; stability line shows brief intervention |
| 14 | Vehicle reset | Flip car / push off track → press R | Upright at spawn, velocities zeroed, input cleared, `development reset` logged |
| 15 | Input clearing after unpossession | Drive, press E | Overlay decays to zero; car coasts to stop; no input response while unpossessed |
| 16 | Profile switching | Swap BP_TestVehicle's data asset between the three DAs, PIE each | Feel matches profile table (steering speed, grip forgiveness); debug line shows correct profile/drive type |
| 17 | Reproducibility | PIE → stop → PIE again | Same behavior each run; reset state recaptured (reset returns to spawn) |
| 18 | Performance at 60 FPS | `stat fps` + `stat unit` during accel/brake/slalom | ≥ 60 FPS on target PC; game thread not dominated by vehicle code |

## Manual assist checks (without instruments)

- **TC:** the `[ApexDrive] TC` debug value must exceed 0 while spinning driven wheels on the paint patch and stay 0 under normal acceleration.
- **ABS:** the `ABS` value must exceed 0 only while skidding under brake, never during normal driving.
- **Stability:** the `Stability` value must stay 0 in normal cornering and appear briefly in severe yaw.

## Logging expectations

Important state changes only, via `LogApexDrive`: possession/unpossession,
reverse enter/leave, gear changes, reset. No per-frame log lines by design.
