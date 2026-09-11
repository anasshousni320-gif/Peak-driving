# ApexDrive — Release Slice (Step 12)

## 1. What Step 12 changed (code)

- **Settings** (`Core/ADGameUserSettings`): graphics preset 0–3 through engine
  scalability setters (view distance biased up, AA never below TAA), master +
  music volumes (master scales ambience loops live).
- **Stability**: save sanitize drops unknown catalogue VehicleIDs on load;
  starter grant validated; ped population loop hoisted to O(n); garage
  retrieve warns on spawn failure.
- **Auto quality** (`Gameplay/ADAutoQualityManager`, 1 Hz EMA): L0 full →
  L1 peds ×0.6 → L2 traffic capped → L3 rain VFX off; recovers 2× slower.
  Levers: `ADDensityManager` population scale + traffic cap,
  `ADAtmosphereManager` rain kill switch.
- **Packaging**: `DefaultGame.ini` Development-gated cook/pak block;
  maps-to-cook commented until the `L_` assets land (same rule as the
  startup-map comments in `DefaultEngine.ini`).

## 2. Slice contents (playable loop)

District spawn → possess → drive → traffic → mission triggers → police/
wanted → events → money/XP → garage store/retrieve → upgrades (Core
interface) → visual presets → save → reload → settings → restart. Level
needs: district map + all Step 7–11 manager actors + `DA_*` assets (see each
step's plan for the placement tables).

## 3. Budgets (design targets — measure before claiming)

Manager ticks ≤ their intervals (traffic/police 0.5 s, missions 0.1 s, peds
1 s, events 1 s, density 2 s, quality 1 s); populations capped (traffic hard
cap, police 6, peds 30, events 3); zero per-frame world scans; zero per-frame
logs (Verbose only in tight paths). Numbers go in the Step 12 plan's
profiling section after the UE-box run.

## 4. Known limits (observed statically, not at runtime)

- No compiler on the Step 12 box: build + QA matrix unexecuted.
- `Content/` holds no `L_` maps yet: packaging gate blocked on level art.
- Traffic does not yield to pedestrians; wetness has no physics effect
  (both documented Step 11 limits, unchanged).
