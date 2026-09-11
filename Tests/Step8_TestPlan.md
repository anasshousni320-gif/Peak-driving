# Step 8 — Mission Framework Test Plan

> Scope: framework tests on top of the Step 7 district (`L_FirstDistrict`) with
> Step 6 traffic active. No final mission HUD (debug component is the display).
> Result policy: `NOT VERIFIED — REQUIRES UE 5.3 EDITOR/BUILD TEST` until run.

## Editor setup (once per test map)

1. Place one `AADMissionManager` in the level.
2. Create `DA_Mission_001/002/003` (see `Documentation/MissionDesign/MissionFramework.md`)
   and list them in the manager's `MissionDefinitions`.
3. Place `AADMissionLocationMarker` actors for every `TargetActorTag`
   (`MISSION_001_A/B/C`, `MISSION_002_DEST`, `MISSION_003_ZONE/DEST`) and set matching radii.
4. Place one `AADMissionTriggerVolume` per mission start (garage exit recommended),
   each pointing at its `DA_Mission_*`.
5. Attach `UADMissionDebugComponent` to the manager; enable
   `bShowDebugOverlays` (Project Settings > Game > ApexDrive) to see the debug block.
6. Play with traffic enabled (default district setup).

## Test missions

| Mission | Objectives |
|---|---|
| `MISSION_DRIVE_001` Drive Across District | DriveTo A → DriveTo B → DriveTo final |
| `MISSION_TIMED_002` Timed Drive | DriveTo destination, `TimeLimitSeconds` set (e.g. 120) |
| `MISSION_SPEED_003` Speed Challenge | DriveTo zone → ReachSpeed (e.g. 80 km/h, hold 1 s) → DriveTo return |

## Manual checks (spec §28)

- [ ] **T1 Availability** — fresh map: 001 Available (no prereqs); 002/003 as configured
  (e.g. 002 requires 001 Completed → Locked until 001 completes, then Available).
- [ ] **T2 Start** — drive into the trigger: mission Active, first objective Active,
  debug block shows mission + objective + progress.
- [ ] **T3 Sequence** — complete objective 1: it deactivates, objective 2 activates,
  objective 1 stops updating (status frozen).
- [ ] **T4 Location** — drive to the marker: completion at `RadiusCM`, no early trigger.
- [ ] **T5 Timer** — 002: timer counts down in telemetry; expiry → Failed with
  "Time expired."; restart allowed if `bAllowRestart`.
- [ ] **T6 Speed** — 003: below target = no completion; reach + hold = completion;
  creeping at target-1 km/h must not complete.
- [ ] **T7 Completion** — all objectives complete → Completed, `OnMissionReward`
  fires with the configured amounts, runtime clears, manager idle.
- [ ] **T8 Failure** — force failure (timer expiry or `ReportPlayerDamage` over budget
  on a mission with AvoidDamage): Failed, objectives stop, reason shown, restart per config.
- [ ] **T9 Cancel** — `CancelActiveMission` mid-run: objectives stop, no invisible actors
  left (outliner check), player can drive freely, world valid.
- [ ] **T10 Restart** — PIE restart / level reload: manager re-registers, no stale refs,
  missions startable again; no duplicate-state warnings in the log.
- [ ] **T11 Traffic** — run all three missions with traffic Medium: traffic spawns/drives,
  mission updates unaffected, no traffic code paths changed (review).
- [ ] **T12 Perf** — stat unit + `stat game`: note FPS/frame time with manager idle vs
  active, debug on vs off. Budget: manager update < 0.2 ms at 10 Hz (estimate).

## Automation (run in-editor: Window > Test Automation > ApexDrive.Missions.*)

- `State Transition Table` — legal/illegal moves + terminal states.
- `Definition Validation` — valid pass; empty ID / no objectives / duplicate IDs fail.
- `Objective Factory And Lifecycle` — one class per type; null-world/pawn safe.
- `AvoidDamage Budget` — under budget Active; over budget Failed; zero budget strict.
- `Runtime Mission Timer` — expiry fails with a reason, no world needed.

## Failure-condition sweep (spec Test 8 support)

- Timer expiry, AvoidDamage over budget, StayInsideArea exit (add to a scratch mission),
  cancel, level reload mid-mission, trigger re-entry while Active (must not double-start),
  two triggers for the same mission (second start rejected while busy).
