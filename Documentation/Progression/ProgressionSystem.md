# ApexDrive — Progression & Customization (Step 10)

> Data owns values, subsystems own state, the manager coordinates, glue moves
> pawns. No progression logic in vehicle physics; no UI logic in systems.

## 1. Layout

```
Core/ADVehicleModifiers.h      FADVehicleStatModifiers + IADStatModifiable
Progression/ADProgressionTypes.h  unlocks/upgrades/catalog/records/telemetry
Progression/ADProgressionConfigDataAsset  XP curve, mission XP, unlocks,
  vehicle/upgrade catalogues, palette/options/presets, capacities (DA_Progression_*)
Progression/ADPlayerProgression  XP/levels/unlocks (+ delegates)
Progression/ADEconomy            validated balance (+ delegates)
Progression/ADVehicleOwnership   FGuid instances + active (+ delegates)
Progression/ADVehicleUpgrades    slot-order/PRereq validation + combined modifiers
Progression/ADVehicleCustomization  paint/wheels/body/presets (visual only)
Progression/ADGarage             placed roster (capacity/lock rules)
Progression/ADProgressionSaveGame  versioned slot payload (v1)
Progression/ADProgressionManager coordinator: transactions, garages, save/load
Progression/ADProgressionDebugComponent  4 Hz on-screen block (dev only)
Gameplay/ADGarageCoordinator     spawn/despawn/possess/loadout/paint application
Gameplay/ADProgressionRewardBridge  mission/police/event rewards into primitives
Vehicles/ADVehicle(.h/.cpp)      implements IADStatModifiable (plumbing only)
Vehicles/ADVehicleHandlingComponent  SetStatModifiers + read-point scaling
```

## 2. Key contracts

- Upgrades compute `FADVehicleStatModifiers` (multiplicative stacking, one live
  level per slot); pawns receive them through `IADStatModifiable`. The vehicle
  never knows upgrades exist.
- Mission rewards translate in glue: money → `EarnMoney`, completion →
  `RecordMissionCompleted` (table XP, idempotent — state+reward delegates both
  fire), catalogue-matching IDs → `GrantVehicle`, rest → `GrantUnlock`.
- Save v1: XP, money, unlocks, instances, upgrades, paint, garages, missions.
  Newer versions rejected, older rejected with a migration log point, unknown
  IDs sanitized, missing/corrupt slot → fresh profile + starter grant.

## 3. Authoring

`DA_Progression_*` per §config header; garages placed with stable `GarageID`s;
bridge/coordinator/manager actors placed once per level. Paint needs a
`PaintColor` vector parameter in vehicle materials (else skipped silently).

## 4. Performance

Zero ticks (manager, coordinator: none; debug 4 Hz gated). No world scans
except rare sell/save paths. Ownership O(n) small-n; upgrades O(slots).

## 5. Not built

Shops/HUD UI (delegates + telemetry ready), reputation currency, loans,
multi-profile slots, cloud saves, Steps 11–12.
