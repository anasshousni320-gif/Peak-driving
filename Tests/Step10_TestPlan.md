# Step 10 — Progression & Customization Test Plan

> `NOT VERIFIED — REQUIRES UE 5.3 EDITOR/BUILD TEST` until run.

## Editor setup (once, `L_FirstDistrict`)

1. Create `DA_Progression_Default` (`UADProgressionConfigDataAsset`): XP curve
   (e.g. 100/250/500), `MissionXP` (`MISSION_DRIVE_001` → 150), unlocks
   (`UNLOCK_GARAGE_2` level 2; `UNLOCK_SPORTS` requires `MISSION_DRIVE_001`),
   catalog (`VEH_SEDAN` price 1000 + pawn class; `VEH_SPORTS` gated),
   upgrades (`ENG_1` 500/+10% engine → `ENG_2` 1000/+25%; brake/tire rows),
   palette/wheels/presets, `StarterVehicleID` = `VEH_SEDAN`.
2. Place: `AADProgressionManager` (+ config), `AADGarage` (`GARAGE_DISTRICT_1`,
   in front of the district garage), `AADGarageCoordinator`,
   `AADProgressionRewardBridge`, mission + police + event managers (Steps 8/9).
3. Automation first: `ApexDrive.Progression.*` (6 tests, slot IO untouched).

## Manual checks (§TEST)

1. [ ] XP/levels — complete `MISSION_DRIVE_001`: +150 XP; reach 100 → level-up
   log + delegate; multi-threshold grant levels in order.
2. [ ] Unlocks — level 2 grants `UNLOCK_GARAGE_2`; mission completion grants
   `UNLOCK_SPORTS`; unknown IDs rejected with a warning.
3. [ ] Money — mission reward credits; overspend rejected, balance untouched;
   negative amounts rejected; cap enforced.
4. [ ] Acquisition — buy `VEH_SEDAN` (deducts, instance appears, becomes active
   if first); gated `VEH_SPORTS` blocked until unlock; capacity enforced.
5. [ ] Garage — store active at `GARAGE_DISTRICT_1` (pawn despawns); retrieve
   (spawns at pad, possesses, loadout applied); full garage rejected; locked
   garage (`RequiredUnlockID`) rejected.
6. [ ] Upgrades — buy `ENG_1` (deducts, installs); `ENG_2` without `ENG_1`
   rejected; install `ENG_2` (replaces L1 effect); telemetry/drive feel changes;
   remove restores stock.
7. [ ] Customization — palette paint applies to meshes with `PaintColor`;
   unknown wheel rejected; `PRESET_STREET` applies wholesale; visual-only
   (0–100 time unchanged).
8. [ ] Save/reload — buy/upgrade/paint/store, PIE-stop, PIE-start: money, XP,
   ownership, upgrades, paint, garage roster persist; delete slot → fresh
   profile + starter grant; corrupt slot (edit version) → defaults + warning.
9. [ ] Mission rewards — money + completion XP granted once (no double XP on
   state+reward delegates); vehicle UnlockID grants ownership.
10. [ ] Multiple vehicles — own 3, switch active, per-instance upgrades/paint
   stay separate; sell middle one (refund 50%, data cleaned, active re-seats).
11. [ ] Police/event — escape pursuit to clear: +escape XP; event completion: +XP.

## Perf capture

- [ ] No manager/coordinator tick (verify `stat game` flat when idle); save
      duration logged; ownership lookup O(n) small-n documented.
