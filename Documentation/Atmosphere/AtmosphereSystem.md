# ApexDrive — World Atmosphere (Step 11)

> Data owns values, small classes own behavior, actors apply state to the
> level. No weather logic in vehicle physics; no pedestrian logic in traffic;
> traffic never includes atmosphere (bridge maps policy in Gameplay).

## 1. Layout

```
Core/ADWeatherDriven.h            effect-actor contract (designer BPs implement)
Atmosphere/ADAtmosphereTypes.h    weather/ped/policy/telemetry + sun math
Atmosphere/ADAtmosphereConfigDataAsset  time/weather/peds/audio/density (DA_Atmosphere_*)
Atmosphere/ADTimeOfDay            24 h clock, flips (world-free)
Atmosphere/ADWeatherSystem        preset blends, auto-change, wetness, lightning (world-free)
Atmosphere/ADPedestrian           blockout walker (Idle/Walking/Crossing, 5 Hz)
Atmosphere/ADPedestrianManager    weighted spawn, band, cap, despawn (1 Hz)
Atmosphere/ADAtmosphereManager    lights/fog/VFX/ambience/lightning application (4 Hz)
Atmosphere/ADDensityManager       policy: ped target + traffic level (0.5 Hz)
Atmosphere/ADAtmosphereDebugComponent  on-screen block (4 Hz, dev only)
Gameplay/ADAtmosphereTrafficBridge  policy int to traffic Density (change-driven)
```

## 2. Contracts

- Effects: `IADWeatherDriven::ApplyWeatherParameters` on the config's
  `RainVFXActorClass` (spawned while raining, follows player, destroyed after).
- Traffic: bridge only; traffic code untouched.
- Ped navigation reuses `IADPoliceRouteProvider` (lane-snapped blockout paths;
  sidewalks are the documented next step; traffic does not yield — stated limit).
- Wetness is published for future handling; physics unchanged by design (§rules).

## 3. Authoring

`DA_Atmosphere_*` per header; wire sun/skylight/fog actors; place the four
managers + bridge + provider; ambience map keys Day/Night/Rain/Storm/Fog/Cloudy;
rain BP class implementing the Core interface; materials need no changes
(paint param pattern from Step 10 untouched).

## 4. Performance

Slow ticks everywhere (4/2/1/0.5 Hz), one-time discovery cached, spawn caps +
per-tick spawn limits, no per-frame logs, debug shipping-gated. Measure in
Step11_TestPlan Test E.

## 5. Not built

Sidewalks/crosswalks data, LOS occlusion for detection, traffic yielding,
wet-grip physics, ocean/water systems, Step 12.
