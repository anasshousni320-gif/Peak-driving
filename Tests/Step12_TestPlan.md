# Step 12 — Release Slice QA Plan

> `NOT VERIFIED — REQUIRES UE 5.3 EDITOR/BUILD TEST` until run. No benchmark
> below is claimed; every number must be measured on the UE box first.

## Automation (editor, no PIE)

Window > Test Automation, run in order; all must pass:

- `ApexDrive.Vehicle.*`, `ApexDrive.Handling.*`, `ApexDrive.Camera.*`
- `ApexDrive.Traffic.*`, `ApexDrive.Missions.*`, `ApexDrive.Police.*`
- `ApexDrive.Progression.*`, `ApexDrive.Atmosphere.*`, `ApexDrive.Release.*`

## Profiling runbook (measure, then optimize)

1. PIE 1080p, `stat unit` + `stat game`: record game/draw/GPU ms idle,
   district cruise, L3 pursuit + storm + 3 events (worst case).
2. `stat ChaosVehicles` (vehicle/physics), `stat AI`? (not engine-provided;
   use per-manager tick costs via `stat game` deep + Insights).
3. Unreal Insights trace (`-trace=cpu,gpu,frame,log`): confirm no manager
   exceeds its budget (traffic 0.5 s, missions 0.1 s, police 0.5 s, peds 1 s).
4. `memreport -full`: record Game + Rendering + Audio MB; re-run after 15 min
   soak: deltas must be ~0 (no leaks; population caps hold).
5. Load times: cold PIE-to-drive seconds; map travel hitch check.

## Full slice loop (PIE, then packaged Development, then Shipping)

Spawn → possess → drive → traffic flows → trigger `MISSION_DRIVE_001` →
complete → reward + XP → `ForceWanted`-free pursuit (commit incident, escape
to clear, escape XP) → event spawns/completes → garage store/retrieve →
buy `ENG_1` → paint preset → save → stop PIE → reload → all persists →
graphics preset Low→Epic applies → restart level → no stale refs.

## Failure matrix (each must degrade, never crash)

- Missing configs (every manager), missing pawn classes, missing garages,
  corrupt/future save version, deleted slot, unknown save IDs, empty
  catalogues, trigger without definition, provider absent, VFX class absent,
  level reload mid-pursuit/mission/storm, double mission start, overspend,
  over-capacity acquire, despawn races (kill -0? no: destroy-while-iterated is
  covered by reverse loops + weak checks — verify by soak, not by code read).

## Packaging gate

1. Development Editor + Development Game compile clean, zero new warnings.
2. Cook `L_FirstDistrict` (+ `L_TestTrack` when present): zero cook errors;
   shader share + pak settings per `DefaultGame.ini`.
3. Packaged Development: full slice loop passes outside the editor.
4. Shipping only after 1–3 + soak: 15 min worst-case, flat memory, no growth
   in traffic/police/ped/event counts beyond caps.
