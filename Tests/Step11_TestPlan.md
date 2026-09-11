# Step 11 — World Atmosphere Test Plan

> `NOT VERIFIED — REQUIRES UE 5.3 EDITOR/BUILD TEST` until run.

## Editor setup (once, `L_FirstDistrict`)

1. Create `DA_Atmosphere_Default` (`UADAtmosphereConfigDataAsset`): presets
   Clear/Cloudy/Rain/HeavyRain/Storm/Fog (Storm: rain 1, lightning 6/min,
   wet 1), ped types (`PED_WALKER` → `BP_Pedestrian`), ambience map
   (Day/Night/Rain/Storm → `SC_` loops), `bDynamicWeather` on for auto tests.
2. Wire the sun: level `DirectionalLight` + `SkyLight` + `ExponentialHeightFog`
   into the atmosphere manager's actor slots.
3. Place: `AADAtmosphereManager` (+ config), `AADPedestrianManager` (+ config),
   `AADDensityManager` (+ config), `AADAtmosphereTrafficBridge`,
   `AADGraphRouteProvider` (Steps 6/9), debug component on the atmosphere manager.
4. Automation first: `ApexDrive.Atmosphere.*` (5 tests).

## Test A — Day/night

- [ ] `SetTimeHours(12→18.5)`: sun swings down, intensity/color lerp to night,
      skylight dims, flip logged once; ambience crossfades Day→Night.
- [ ] Full 24 h at high speed: wraps cleanly, no stuck state.

## Test B — Weather

- [ ] `SetWeather(Storm)`: 8 s blend (telemetry %), rain VFX spawns + follows
      player, fog density rises, lightning flashes + thunder, wetness climbs.
- [ ] Back to Clear: VFX actor destroyed (outliner), wetness dries slowly.
- [ ] Auto-change over 10 min: ≥1 change, never mid-transition jumps.

## Test C — Pedestrians

- [ ] Day: population rises to base; walk/idle/crossing states visible in debug;
      crossing legs cut across roads.
- [ ] Far teleport: distant peds despawn; band refills near player.
- [ ] `SetDensityTarget(0)`: idlers retire, walkers finish, count → 0.

## Test D — Combined

- [ ] Night + Storm + traffic + peds: ped target drops (×0.4×0.2), traffic flips
      Low via bridge, ambience = Storm, lighting stays coherent.
- [ ] Return to day/clear: everything restores, no orphan actors.

## Test E — Performance

- [ ] Soak 5 min (High traffic, 30 peds, storm): record FPS/frame time, ped
      tick cost, no growth beyond caps (traffic stats + ped count + events).
- [ ] Debug on/off delta recorded. Inactive actors removed (outliner).

## Failure sweep

Missing config (frozen time/weather + warning), missing sun refs (no crash),
no provider (free-space ped routes), no VFX class (effects skipped, logged
once), level reload mid-storm (clean re-init).
