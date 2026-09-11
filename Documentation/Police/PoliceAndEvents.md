# ApexDrive — Police & Dynamic Events (Step 9)

> C++ behavior, Data Asset values, Core interfaces between systems. Police
> never includes Vehicles/, Traffic/, Missions/; those systems never include
> Police/. Gameplay glue is the only multi-system knower.

## 1. Layout

```
Core/ADPoliceRouteProvider.h    route-query contract (Gameplay implements)
Core/ADExternalAgentRegistry.h  perception-registry contract (Traffic implements)
Core/ADTrafficControllable.h    (existing) actuation contract, reused for police
Police/ADPoliceTypes.h          states, incidents, level/event defs, telemetry
Police/ADPoliceConfigDataAsset  all tuning (DA_Police_*)
Police/ADWantedSystem           heat 0..100 + data-driven levels + state machine
Police/ADPoliceControllerComponent  one-unit brain (Patrol/Investigate/Pursuit/Search/Returning)
Police/ADPoliceManager          units registry, budgets, spawn/despawn, incidents
Police/ADDynamicEvent           one event instance (duration + blockers + cleanup)
Police/ADEventManager           catalogue, band spawning, cap, cleanup
Gameplay/ADGraphRouteProvider   route contract over AADRoadGraph
Gameplay/ADPoliceMissionBridge  mission states -> police incidents
Traffic/ADTrafficManager        + generic Register/UnregisterExternalAgent (no police concepts)
```

Police vehicles are ordinary `AADVehicle` BP children (tag + component attached
at spawn): composition, not a subclass, so no layer violation.

## 2. Wanted flow

`ReportIncident` / visual heat → `Suspicious` → level table (`Wanted`) →
lost visual → level-timed `Search` → gated `CoolingDown` (decay) → `Clear`.
Pursuer budget = current level's `MaxPursuers`; assignment is nearest-first.
`ForceWanted` / `ResetWanted` for bridge/debug.

## 3. Pursuit

Manager assigns within budget; unit steers intercept-lead pure-pursuit through
`IADTrafficControllable`, holds `FollowDistanceCM`, caps speed, handbrakes at
standstill holds (same convention as traffic). Beyond `LoseSightRadiusCM` the
unit searches (orbit) and the wanted system runs the level's search clock.

## 4. Events

Catalogue in config; 1 Hz manager spawns inside the player band at
lane-snapped points, capped at `MaxActiveEvents`. Blocking events deploy
`IADTrafficControllable` vehicles registered via the Core registry, so traffic
sees them through its unchanged following model. Finish = unregister +
destroy blockers + destroy self.

## 5. Authoring

1. `DA_Police_Default` (`UADPoliceConfigDataAsset`): vehicle classes, levels,
   bands, catalogue (or `EnsureDefaultContent` stocks L1–L3 + 3 events).
2. Level actors: police manager, event manager, route provider, mission bridge.
3. Bridge `WatchedMissions` = stable mission IDs that raise heat.

## 6. Performance (design; measure in Step9_TestPlan)

Police 0.5 s, units ~7 Hz movement, events 1 Hz, one-time world scans cached
at BeginPlay, marker lookups cached, no per-frame logs. Traffic's only added
cost: one weak-array walk per rebuild.

## 7. Not built

LOS occlusion traces, sirens/audio, arrest/busted flow, economy payout,
pursuit menus/HUD, save/load, Steps 10–12. Hooks: `OnWantedChanged`,
`OnPursuitChanged`, `OnEventStateChanged`, telemetry getters.
