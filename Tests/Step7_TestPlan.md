# Step 7 Test Plan — First Playable City District

Prerequisites: build succeeds on the UE 5.3 box (Steps 1–6 gates first);
`L_FirstDistrict` built per `Documentation/World/DistrictPlan.md`; debug
overlays enabled in Project Settings for the debug checks.

All results: `PASS / FAIL / NOT VERIFIED — REQUIRES UE 5.3 EDITOR/BUILD TEST`.

## T1 — Spawn & possession
1. PIE `L_FirstDistrict`.
2. Expect: player in the garage vehicle on the pad (not the default pawn);
   default pawn destroyed; log `player seated in garage vehicle`.
3. Restart PIE twice: same result, no stale references or duplicate vehicles.

## T2 — Playable loop (Step 7 §18)
Spawn → drive out of the garage → Garage Dr → Main Rd → traffic → signalized
intersection → secondary streets → industrial block → Dock Rd → back to
garage → `ResetVehicleToGarage` (or R) → loop repeats.
Expect: full loop drivable both directions; reset is instant and clean.

## T3 — Traffic in the district
1. Enable `Draw Vehicles` + `Draw Road Graph`: count matches `GetStats`
   (Medium ≈ 10, cap ≈ 24 on High).
2. Follow a traffic car: lane keeping on curved/straight segments, correct
   sides, no cutting junction corners into oncoming lanes.
3. Observe 3+ signal cycles: cars stop at red, proceed on green, no
   intersection blocking (gridlock).
4. Drive into traffic: cars react (brake) like any other vehicle; no
   player-only behavior; they resume cleanly after you pass.
5. Let the density run 10 min: no vehicle accumulation, no spawns inside
   buildings (they have no lane geometry), spawn spacing respected.

## T4 — Signals & route continuity
1. `Draw Intersections`: every junction shows its group + controlled node;
   phases alternate per the checkerboard stagger.
2. Drive all 12 segments in both directions: no `bDeadEnd` warnings in the
   log (every approach has a valid turn inside the district).

## T5 — Failure-condition sweep (Step 7 §19)
| Check | Pass criterion |
|---|---|
| Traffic deadlocks | 10 min High density, zero permanent gridlock |
| Disconnected roads | `Draw Road Graph`: all nodes have ≥ 2 connected segments (junction) |
| Wrong lane directions | drive both directions on every segment; oncoming lanes stay oncoming |
| Spawns inside buildings | zero (no lanes exist off-road) |
| Spawn spacing | `Draw Spawn Zones`: no overlap-spawn pops |
| Ignoring lights | none observed across 3+ cycles |
| Player stuck spots | full loop twice; every curb mountable (< 12 cm) or avoidable |
| Broken collision | drive/ram buildings, garage, barriers: solid, no fall-through |
| Missing references | PIE start/end logs free of warnings/errors |
| Broken restart | PIE restart ×3: identical state, no duplicates |
| Streaming issues | n/a (no WP in this level) — record if introduced later |
| FPS drops | T8 scenarios pass targets |
| Physics warnings | `stat physics` + log clean at High density |

## T6 — Garage reset & surfaces
1. Flip the car, press R: upright on pad, neutral-ish state, no drift.
2. Drive 200 m away, call `ResetVehicleToGarage` (console/Blueprint): vehicle
   back on pad, possession unchanged.
3. Telemetry ground readout: `Asphalt` on roads, `Gravel` on parking/loading
   bays (surface registrar working; no `Unknown` on mapped surfaces).

## T7 — District debug views
Toggle each: district + exit boundary boxes, garage pad/heading draw. All
off by default with overlays disabled; no draws in Shipping builds.

## T8 — Performance (record in the table below)
Run each scenario 60 s, record `stat fps / unit / gpu / game / physics`:

| Scenario | FPS | Frame ms | GPU ms | Game ms | Physics ms | Traffic count |
|---|---|---|---|---|---|---|
| Empty district | | | | | | 0 |
| Player only (Medium) | | | | | | |
| High density (cap) | | | | | | |

Targets: ≥ 60 FPS empty/Medium, ≥ 30 FPS High, no runaway physics time.

## Regression gate
Before closing Step 7: run the Step 6 plan (`Tests/Step6_TestPlan.md`) once
on `L_TestTrack` — traffic behavior there must be unchanged by Step 7.
