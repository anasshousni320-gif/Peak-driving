# Step 9 — Police & Dynamic Events Test Plan

> `NOT VERIFIED — REQUIRES UE 5.3 EDITOR/BUILD TEST` until run.

## Editor setup (once, `L_FirstDistrict`)

1. Create `DA_Police_Default` (`UADPoliceConfigDataAsset`, `EnsureDefaultContent`
   values or tuned copies): set `PoliceVehicleClass` + `BlockerVehicleClass`
   (BP children of `AADVehicle`), spawn/event bands.
2. Place: one `AADPoliceManager` (+ config), one `ADEventManager` (+ same config),
   one `AADGraphRouteProvider`, one `AADPoliceMissionBridge` (watched: test IDs).
3. Enable `bShowDebugOverlays` for detection/pursuit/event debug drawing.
4. Automation first: Window > Test Automation > `ApexDrive.Police.*` (5 tests).

## Test 1 — Detection

- [ ] `ReportIncident(DangerousDriving, 12)` via bridge/console: heat rises, Suspicious.
- [ ] Drive inside a patrol unit's blue radius: heat climbs at `DetectHeatPerSecond`,
      Wanted L1 at 25, pursuer assigned, red pursuit line appears.
- [ ] AI-only incident (`bPlayerInvolved=false`): heat unchanged.

## Test 2 — Pursuit

- [ ] Pursuer chases (intercept lead), holds `FollowDistanceCM`, caps `PursuitMaxKMH`.
- [ ] Outrun beyond `LoseSightRadiusCM`: unit → Search (orbit), wanted → Search.
- [ ] Stay hidden past the level's search budget: CoolingDown → decay → Clear.
- [ ] Reappear mid-search: back to Wanted without new incidents.
- [ ] End state: units ReturnToPatrol, no stuck full-throttle units.

## Test 3 — Dynamic event

- [ ] With traffic Medium, wait ≤ `EventCheckIntervalSeconds` ×2: event spawns in
      the player band on a road (orange sphere), blockers placed, traffic slows/
      stops behind them (following model via perception registry).
- [ ] Duration expiry: Completed, blockers unregistered + destroyed, actor gone
      (outliner check), `OnEventStateChanged` fired.
- [ ] `ClearEvent`/`ClearAllEvents`: same cleanup, no orphans.

## Test 4 — Multiple police

- [ ] `ForceWanted(80)` (L3): exactly 3 pursuers, total units ≤ `MaxActivePolice`.
- [ ] 5-minute soak at High traffic: no spawn errors, no unbounded growth
      (`stat game`, traffic stats + police telemetry recorded).
- [ ] Level reload mid-pursuit: clean re-init, no stale refs, patrol re-seeds.

## Mission bridge

- [ ] Start a watched mission: heat +`StartHeat`, nearest patrol investigates.
- [ ] Fail it: heat +`FailHeat`. Unwatched mission: no heat change.

## Perf capture

- [ ] Record: FPS/frame time (idle vs L3 pursuit vs 3 active events), manager tick
      cost, debug on/off delta. Budgets are estimates until measured here.
