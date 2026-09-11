# ApexDrive — Mission Framework (Step 8)

> C++ defines types and behavior; Data Assets define missions. No mission logic
> lives in vehicles, traffic, camera, physics or UI.

## 1. Architecture

```
UADMissionDefinition (DA_Mission_*, config only)
  -> UADMissionRuntime (state: cursor, timers, finish reason)
    -> AADMissionManager (registry, states, events, bridges)
      -> UADMissionObjective (polymorphic, one per type)
      -> AADMissionTriggerVolume (overlap -> StartMission)
      -> AADMissionLocationMarker (named point + radius)
      -> UADMissionDebugComponent (4 Hz on-screen block, dev only)
```

- **Definitions** hold configuration (IDs, prereqs, objective defs, rewards, timer).
- **Runtime** holds run state and advances the sequence; it never touches UI.
- **Manager** is the only entry point (starts, cancels, evaluates, broadcasts).
- **Objectives** report their own state; only runtime/manager complete missions.
- Normal objectives run **sequentially**; constraint objectives (`AvoidDamage`,
  `StayInsideArea`) activate at start and guard the whole run. Parallel
  objectives later = new scheduling policy inside `UADMissionRuntime` only.

## 2. Cross-system contracts (no hard dependencies)

| Direction | Mechanism |
|---|---|
| Missions observe the player | Generic `APawn` + Core `IADTrafficControllable` (speed); never `AADVehicle` |
| Damage in | `AADMissionManager::ReportPlayerDamage` — Gameplay glue binds `AADVehicle::OnVehicleImpact` → manager |
| Traffic targets in | `SetObjectiveTarget` / `TargetActorTag` actors — generic `AActor`, never traffic types |
| Traffic disruption out | None in Step 8 (documented Step 9 extension point) |
| Missions out | `OnMissionStateChanged`, `OnObjectiveUpdated`, `OnMissionReward` + `GetActiveTelemetry` |
| Save later | `GetSaveSnapshot()` / `GetCompletedMissionIDs()` — stable `FName` IDs only |

## 3. States

- Mission: `Locked -> Available -> Active -> Completed | Failed | Cancelled`;
  terminal states may return to `Available` only via restart when `bAllowRestart`
  is set. Illegal transitions are rejected with a warning
  (`ADMissionCanTransition`, covered by automation).
- Objective: `Inactive -> Active -> Completed | Failed`; objectives never touch
  the mission state directly.

## 4. Prerequisites (minimal, extensible)

`CompletedMission`, `MinCompletedCount`, `CustomFlag`. Reputation / vehicle /
district gates are **not** implemented: future systems call
`SetCustomFlag(FlagName, Value)` (e.g. `REPUTATION_5`, `HAS_SPORTS_CAR`,
`DISTRICT_UNLOCKED`) and existing `CustomFlag` prereqs start working with no
mission-code changes.

## 5. Rewards

`FADMissionReward { Money, Reputation, UnlockIDs }` is produced on completion
via `OnMissionReward`. No economy exists in Step 8; amounts are data for Step 10.

## 6. Authoring a mission (editor)

1. Content Browser → Right-click → Miscellaneous → Data Asset →
   `UADMissionDefinition` → name it `DA_Mission_<Name>` (e.g. `DA_Mission_Drive_001`).
2. Set `MissionID` (e.g. `MISSION_DRIVE_001` — stable, never rename),
   `DisplayName`, `Description`, `Rewards`, `TimeLimitSeconds` (0 = none).
3. Add objectives in order; per-type fields are documented on
   `FADMissionObjectiveDef` (tooltip source of truth).
4. Prefer `TargetActorTag` + placed `AADMissionLocationMarker` actors over raw
   `TargetLocation` coordinates (markers are movable without touching the asset).
5. Drop markers, one trigger volume (point at the asset), and register the asset
   in the level's `AADMissionManager.MissionDefinitions`.

## 7. Test missions (Step 8 §22)

| Asset | MissionID | Objectives |
|---|---|---|
| `DA_Mission_Drive_001` | `MISSION_DRIVE_001` | DriveTo A (tag `MISSION_001_A`) → DriveTo B (`MISSION_001_B`) → DriveTo final (`MISSION_001_C`) |
| `DA_Mission_Timed_002` | `MISSION_TIMED_002` | DriveTo `MISSION_002_DEST`; `TimeLimitSeconds` 120; prereq: 001 Completed |
| `DA_Mission_Speed_003` | `MISSION_SPEED_003` | DriveTo `MISSION_003_ZONE` → ReachSpeed 80 km/h hold 1 s → DriveTo `MISSION_003_DEST` |

Assets are editor-created (no compiler on the Step 8 box); the table above plus
§6 is the exact configuration. Automation equivalents are built in code in
`ApexDriveMissionTests.cpp`.

## 8. Performance

- Manager ticks at 10 Hz (`TickInterval`), early-outs when idle (one branch).
- Objectives cache marker/tag lookups on `Activate`; per-update work is
  distance/speed arithmetic only — no world scans, no per-frame logging.
- Debug component ticks at 4 Hz, gated by `bShowDebugOverlays` + local switch;
  compiled out in shipping. Measured values: NOT MEASURED — see test plan T12.

## 9. Deliberately not built (Step 9+ hooks)

Police/wanted, economy/progression, garage/ownership, pedestrians, weather,
story/dialogue, cinematics, multiplayer, final HUD, full save/load. Each has a
named hook above instead of an implementation.
