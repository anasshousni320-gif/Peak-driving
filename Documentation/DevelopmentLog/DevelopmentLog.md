# ApexDrive — Development Log

> Append-only. One `## [date] Step N` heading per work session, newest first.
> Every entry records: what was built, decisions taken and why, what was
> deliberately left out, and the next step.

## [2026-09-10] Step 12 — Optimization, Stability & Release Slice

### Built

**New:** settings preset + volumes (`Core/ADGameUserSettings`); quality
levers (`ADDensityManager` scale/cap, `ADAtmosphereManager` rain switch);
`Gameplay/ADAutoQualityManager` (1 Hz EMA governor, existing levers only);
`Tests/ApexDriveReleaseTests.cpp` (settings/sanitize/modifier tests);
`Tests/Step12_TestPlan.md` (automation order, profiling runbook, slice loop,
failure matrix, packaging gate);
`Documentation/Release/ReleaseSlice.md`; packaging block in
`Config/DefaultGame.ini` (Development-gated, maps commented until assets land).

**Modified:** progression load sanitize + starter validation; ped loop O(n);
garage-retrieve spawn warning; ambience loops scale with master volume.

### Decisions

| Decision | Choice | Why |
|---|---|---|
| Auto quality | Drives existing levers, never render settings | Player settings stay explicit; governor only sheds population/effects |
| Downgrade fast, recover slow | 5 s down, 10 s up | Hitches hurt more than headroom helps |
| Packaging | Development first, Shipping after QA | Matches the repo's shippable-main discipline |

### Static verification

No cross-system includes added (Gameplay holds the only Traffic touch, as
before); no ticks added below 1 Hz except pre-existing mission 10 Hz;
logging stays transition-level. No compiler here — build, profiling numbers,
QA matrix and packaging all gated on the UE 5.3 box. Nothing measured,
nothing claimed.

## [2026-09-10] Step 11 — World Atmosphere

### Built

**New:** `Core/ADWeatherDriven.h` (effect-actor contract); `Atmosphere/` —
types + sun math, config asset, clock, weather blender (auto/wetness/
lightning), blockout pedestrian, ped population, atmosphere applier
(lights/fog/VFX/ambience/flash), density policy, debug component;
`Gameplay/ADAtmosphereTrafficBridge` (policy to traffic Density);
`Tests/ApexDriveAtmosphereTests.cpp` (5 world-free tests),
`Tests/Step11_TestPlan.md`, `Documentation/Atmosphere/AtmosphereSystem.md`.

**Modified:** none outside `Atmosphere/`, `Gameplay/` adds, docs, tests.
Steps 1–10 untouched.

### Decisions

| Decision | Choice | Why |
|---|---|---|
| Ped paths | Lane-snapped blockout via existing route provider | No new interfaces; sidewalks documented next |
| Wetness | Published only, physics unchanged | Rules forbid weather logic in vehicle physics |
| Traffic link | Gameplay bridge mapping policy ints | Traffic code untouched; change-driven writes |
| Audio | Two crossfading loops (Presentation pattern) | Matches vehicle-audio precedent, no new modules |

### Static verification

Atmosphere/ includes Core + engine only; Gameplay holds the sole
Traffic include; ticks 4 Hz or slower; debug shipping-gated. No compiler
here — first build + Step 11 plan on the UE 5.3 box.

### Next step

Step 12 — Optimization & Release Slice (profile the slow-tick budgets above).

## [2026-09-10] Step 10 — Progression & Customization

### Built

**New:** `Core/ADVehicleModifiers.h` (`FADVehicleStatModifiers` +
`IADStatModifiable`); `Progression/` — types, config asset, XP/unlocks,
economy, ownership, upgrades, visual customization, garage actor, versioned
save object, manager (transactions, garages, save/load, telemetry, debug
text), debug component; `Gameplay/` coordinator (spawn/possess/loadout/paint)
+ reward bridge (mission/police/event intake, idempotent completion XP);
`Tests/ApexDriveProgressionTests.cpp` (6 world-free tests),
`Tests/Step10_TestPlan.md`, `Documentation/Progression/ProgressionSystem.md`.

**Modified:** `Vehicles/ADVehicle.h/.cpp` (implements `IADStatModifiable`;
engine/brake scaling in the pipeline), `ADVehicleHandlingComponent.h/.cpp`
(modifier storage + steering/grip/top-speed read-point scaling). Plumbing
only: zero upgrade/shop/ownership concepts in vehicle code.

### Decisions

| Decision | Choice | Why |
|---|---|---|
| Modifier path | Core struct + interface, vehicle scales inputs | Same pattern as `IADTrafficControllable`; progression never includes Vehicles/ |
| One live level per slot | Installing L2 replaces L1 effect | Predictable stacking (multiplicative), no hidden double-dips |
| Completion XP idempotent | `RecordMissionCompleted` returns first-record status | State + reward delegates both fire per mission; XP granted once |
| Visual vs performance | Separate classes by construction | Paint cannot express multipliers; upgrades cannot express colors |
| Save v1 strict | Newer/older rejected to defaults + log | Single-version step; explicit migration point for v2 |

### Static verification

Progression/ includes Core + engine only; cross-system includes confined to
Gameplay glue; no ticks in manager/coordinator; debug shipping-gated. No
compiler here — first build + Step 10 plan on the UE 5.3 box.

### Next step

Step 11 — World Atmosphere (ambient life on top of the event tragedy hooks).

## [2026-09-10] Step 9 — Police & Dynamic Events

### Built

**New:** `Source/ApexDrive/Core/` `ADPoliceRouteProvider.h` (`IADPoliceRouteProvider`),
`ADExternalAgentRegistry.h` (generic perception-registry contract);
`Source/ApexDrive/Police/` — `ADPoliceTypes.h`, `ADPoliceConfigDataAsset.h/.cpp`
(`DA_Police_*`, `EnsureDefaultContent`: L1–L3 + 3 events), `ADWantedSystem.h/.cpp`
(heat/state machine, world-free), `ADPoliceControllerComponent.h/.cpp`
(Patrol/Investigate/Pursuit/Search/Returning via `IADTrafficControllable`),
`ADPoliceManager.h/.cpp` (budgets, capped spawn/despawn, 0.5 s tick),
`ADDynamicEvent.h/.cpp` (duration + blockers + total cleanup),
`ADEventManager.h/.cpp` (band spawning, cap, 1 Hz tick);
`Source/ApexDrive/Gameplay/` `ADGraphRouteProvider.h/.cpp` (contract over the
road graph), `ADPoliceMissionBridge.h/.cpp` (mission states to incidents);
`Source/ApexDrive/Tests/ApexDrivePoliceTests.cpp` (5 world-free tests),
`Tests/Step9_TestPlan.md`, `Documentation/Police/PoliceAndEvents.md`.

**Modified:** `Traffic/ADTrafficManager.h/.cpp` (+ generic
`Register/UnregisterExternalAgent` + perception loop; no police/event concepts
— justified: blockers and police must be visible to traffic AI, and no other
clean path exists).

### Decisions

| Decision | Choice | Why |
|---|---|---|
| Police home | New `Police/` system (not `Missions/`) | Step 9 size (police + events + wanted) triggers the arch doc's own "split out later" clause |
| No police vehicle subclass | BP `AADVehicle` + spawned component | Subclassing would force Police to include Vehicles/; composition keeps layers clean |
| Road use without Traffic includes | Core route-provider interface, Gameplay implements | Only sanctioned cross-system path; Traffic untouched by police code |
| Traffic visibility | Generic external-agent registry on the traffic manager | Perception-only, system-agnostic (works for future breakdowns too); minimal justified touch |
| Detection | Distance-only this step | Single LOS trace per unit is the documented next extension, not this step's cost |

### Static verification

Police/ includes Core + engine only (no Vehicles/Traffic/Missions/UI);
Gameplay/ADGraphRouteProvider.cpp is the sole new cross-system includer
(sanctioned glue); delegates symmetric in Begin/EndPlay; debug shipping-gated.
No compiler here — first build + Step 9 plan on the UE 5.3 box.

### Next step

Step 10 — Progression & Customization on top of police/mission events
(rewards consumed, heat persistence hooks ready).

## [2026-09-10] Step 8 — Mission Framework

### Built

**New:** `Source/ApexDrive/Missions/` — `ADMissionTypes.h` (mission/objective/
prereq/reward/telemetry/save structs + `ADMissionCanTransition` table),
`ADMissionDefinition.h/.cpp` (`UPrimaryDataAsset`, stable `MissionID`,
`ValidateDefinition`), `ADMissionObjective.h/.cpp` (polymorphic base + 8
concrete objectives; constraints `AvoidDamage`/`StayInsideArea` guard the run),
`ADMissionRuntime.h/.cpp` (sequential execution, mission timer, finish reason),
`ADMissionManager.h/.cpp` (registry, Locked/Available/Active/Completed/Failed/
Cancelled, single-active 10 Hz updates, UI delegates, save snapshot,
damage/target bridges), `ADMissionTriggerVolume.h/.cpp` (overlap-to-start, no
Tick), `ADMissionLocationMarker.h/.cpp` (tag-addressable locations),
`ADMissionDebugComponent.h/.cpp` (4 Hz on-screen block, dev-only),
`Source/ApexDrive/Tests/ApexDriveMissionTests.cpp` (5 world-free automation
tests), `Tests/Step8_TestPlan.md` (12 manual checks + failure sweep),
`Documentation/MissionDesign/MissionFramework.md` (architecture + authoring guide).

**Modified:** `ADMissionLocationMarker.h` (removed unneeded editor-sprite member).

### Decisions

| Decision | Choice | Why |
|---|---|---|
| Objective defs | `FADMissionObjectiveDef` structs in the asset; polymorphic `UObject` runtime | Data stays asset-editable; per-type logic stays out of a giant switch (only the factory switches) |
| Constraints | Avoid/StayInside active whole run; mission completes around them | Sequential Step 8 stays simple; parallel policy later touches only the runtime |
| Player observation | Generic `APawn` + Core `IADTrafficControllable` | Missions never include Vehicles/ or Traffic/ (Architecture 1/4) |
| Damage/targets in | Manager bridges (`ReportPlayerDamage`, `SetObjectiveTarget`) | Vehicle/traffic specifics stay in Gameplay glue, not in mission classes |
| Manager cadence | 10 Hz TickInterval, early-out when idle | Location/speed/timer objectives need no per-frame precision |
| Log category | Reused `LogApexDrive` | No new category needed; keeps the diff minimal |

### Deliberately not built

Police/wanted, economy/progression, garage/ownership, pedestrians, weather,
story/dialogue, cinematics, multiplayer, final HUD, full save/load. Hooks
(delegates, telemetry snapshot, custom flags, target injection) documented in
`MissionFramework.md` §2/§4.

### Static verification

Missions headers include Core + engine only (grep-checked: no Vehicles/,
Traffic/, Presentation/, UI/ includes); manager/runtime/objectives include
cycles none (objectives know nothing of runtime/manager); delegates bound/
unbound symmetrically in Begin/EndPlay; debug paths `#if !UE_BUILD_SHIPPING`
+ `bShowDebugOverlays` gated with Tick disabled in shipping. No compiler on
this machine — first build + Step 8 plan run on the UE 5.3 editor box.

### Next step

Step 9 — Police & Dynamic Events on top of the mission events
(`OnMissionStateChanged` can raise wanted levels; `SetObjectiveTarget` can
hand pursuit vehicles to Follow objectives).

## [2026-09-10] Step 7 — First Playable City District

### Built

**New:** `Source/ApexDrive/Gameplay/ADDistrictPlayerStart.h/.cpp` (Gameplay glue:
garage pad orchestration — spawns/accepts the possessable district vehicle,
auto-possesses the local player controller with a bounded retry, destroys the
GameMode's default pawn after seating, `ResetVehicleToGarage()` full reset
reusing `TrafficResetToLane`, debug draw), `Source/ApexDrive/World/`
`ADDistrictBounds.h/.cpp` (named district/exit volumes, containment query,
boundary debug) + `ADDistrictSurfaceComponent.h/.cpp` (registers district
physical materials with `UADSurfaceTypeLibrary` — the registrar the Step 3.5
surface header anticipated; telemetry ground readout now works district-wide),
`Documentation/World/DistrictPlan.md` (areas A–E, 9-node/12-segment road
authoring table, signal stagger, level construction guide, performance
budget), `Tests/Step7_TestPlan.md` (playable loop, failure-condition sweep,
performance capture).

**Removed:** the dangling `UADVehicleInputComponent::OnResetToStartAction`
declaration + `ResetToStartAction` asset slot — declared in Step 2, never
defined or bound (documented leftover; unreachable, no behavior change).

**Modified:** `Config/DefaultEngine.ini` (commented district startup-map
block), `ProjectArchitecture.md` §2/§8 (Content/Maps/City row; L_FirstDistrict
ships without World Partition, structured for lossless conversion later).
No C++ changes in Vehicles/Traffic behavior — Steps 1–6 untouched.

### Decisions

| Decision | Choice | Why |
|---|---|---|
| Spawn glue home | `Gameplay/` actor, not Level Blueprint | Architecture §1: multi-system orchestration belongs in the glue layer; reusable across districts |
| Vehicle reset | Reuse `TrafficResetToLane` | It already does the full reset (teleport, zero motion/input, gear 1) — no duplicated pipeline state |
| District exits | Marked, geometry-free | A stub road would dead-end the traffic graph (`bDeadEnd` hold); future districts extend segments cleanly |
| World Partition | OFF for the district | ~360 m block gains nothing from 512 m cells; actor-group structure keeps WP conversion lossless later |
| Level content | Editor-built, C++ provides support actors | No compiler/engine here; level is a content artifact (Docs-only deliverable), C++ stays minimal per Step 7 §21 |

### Static verification

Layering holds: Gameplay glue includes Core + Vehicles (sanctioned
coordinator), World includes Core only; Traffic/Vehicles untouched behaviorally.
All new UPROPERTY/UFUNCTION signatures match usage; delegates declared before
use; debug draws `#if !UE_BUILD_SHIPPING` + `bShowDebugOverlays` gated;
Tick disabled unless the debug view is on. No compiler on this machine —
first build + `L_FirstDistrict` construction + the Step 7 plan run on the
UE 5.3 editor box, same gate as Steps 2–6.

### Next step

Step 8 — Missions: objective framework, first delivery/checkpoint missions on
top of the district (mission triggers read district bounds; no police yet).

## [2026-09-10] Step 6 — Traffic System Foundation

### Built

**New:** `Source/ApexDrive/Core/ADTrafficControllable.h` (`IADTrafficControllable`
+ `FADTrafficCommand` — the Core-owned vehicle contract; no layer violations),
`Source/ApexDrive/Traffic/` — `ADTrafficTypes.h` (stable ids, lanes, turn
connections, telemetry/stats, agent views), `ADTrafficConfigDataAsset.h`
(all tunables: density, vehicle set, driving, lights, spawn ranges, perf),
`ADRoadNode`/`ADRoadSegment` (spline + derived lane layout), `AADRoadGraph`
(deterministic ids 1..N, adjacency, BFS routing, turn classification/mapping),
`AADTrafficIntersection` (signal groups, Red→Green→Yellow→Red, config
timings), `UADTrafficControllerComponent` (lane following, time-gap
following, light stop planning, pure-pursuit steering, stuck recovery),
`AADTrafficManager` (density targets, spawn/despawn, centralized throttled
updates, distance thinning, 5 debug views + stats line),
`Tests/ApexDriveTrafficTests.cpp` (7 world-free automation tests),
`Tests/Step6_TestPlan.md` (automated + 20 manual checks),
`Documentation/Traffic/TrafficSystem.md`.

**Modified:** `ApexDrive.h/.cpp` (+`LogADTraffic` category), `AADVehicle`
(implements `IADTrafficControllable` — commands feed the same
`FADVehicleInputState` the player uses; standstill handbrake path avoids
arming the brake→reverse state machine; lane reset + recovery grace;
per-BP `bStaticTrafficObstacle` for blockers). No changes to Steps 1–5
behavior: all additions behind the interface.

### Decisions

| Decision | Choice | Why |
|---|---|---|
| Vehicle coupling | Core interface `IADTrafficControllable`, implemented by `AADVehicle` | Architecture §1/§4: Traffic must not include Vehicles; the pawn knows nothing about traffic |
| Command path | Traffic writes `FADVehicleInputState` (the documented AI entry point) | One movement pipeline for player + AI; assists/reverse logic keep working |
| Standstill handling | Handbrake command at standstill | `AADVehicle`'s S-key state machine would flip a braked stopped car into reverse gear |
| Lanes | Derived from segment spline + layout (no per-lane actors) | Designer edits one spline; lane math is pure and testable |
| Stable ids | Deterministic 1..N ints on graph finalize (lazy, sorted by instance id) | Save-compatible (§30); BeginPlay order irrelevant; no raw refs persist |
| Routing | BFS over (segment, direction), deterministic expansion; wander fallback | Small networks; correctness + determinism first (§11); A* later |
| Intersection crossing | Lane-entry transform reset in a 150 cm window | Step 6 scope; free-form turn arcs documented as future work |
| Perception | Manager-built agent views (interface casts incl. player pawn) | No player-only hack (§20); O(n) per update tick, not per frame |
| Performance | Manager updates throttled (0.5 s), distant-vehicle decision thinning, zero-allocation tick paths | §26 without speculative complexity |
| Tunables | One `UADTrafficConfigDataAsset`; no constants in AI code | Data-driven rule (§29) |

### Deliberately not built

No police/wanted, no missions, no pedestrians, no wake/sleep physics LOD,
no pooling (call structure ready), no signal wiring for green waves,
no road-graph editor tool (actors only), no save/load (ids ready).

### Validation

Static: Traffic includes no `Vehicles/` header (config stores
`TSubclassOf<AActor>`; casts go through the Core interface); no circular
includes (manager↔intersection is cpp-side, one-directional at header
level); all Chaos/pawn calls route through verified `AADVehicle` accessors;
world-free tests cover turn/lane/id/command math. No compiler on this
machine — first build on the UE 5.3 box gates Step 6 (same as Steps 2–5).

### Next step

Step 7 — City district: production road network at scale (graph coverage),
World Partition interplay for traffic (per-cell registration), and pooling
replacing despawn-destroy once vehicle counts justify it.

## [2026-09-10] Step 5 — Look-Input Camera Orbit & Camera Mode Persistence

### Built

**New:** `Source/ApexDrive/Core/ADGameUserSettings.h/.cpp` (`UADGameUserSettings`,
registered as `GameUserSettingsClass` in `DefaultEngine.ini`; stores the last
camera mode as a validated `uint8`, persisted immediately via
`ApplySettings`→`SaveSettings`), `Source/ApexDrive/Tests/ApexDriveCameraTests.cpp`
(5 world-free automation tests: orbit integrate/clamp, return-to-follow,
kill switch/fixed modes, orbit-state contract, settings validation),
`Tests/Step5_TestPlan.md` (17 manual checks).

**Modified:** `ADCameraTypes.h` (+`FADLookOrbitState`, +`FADVehicleCameraModeChanged`
delegate), `ADVehicleCameraDataAsset.h` (+7 `Camera|Look` fields: rates, clamps,
return delay/speed, `LookOrbitStrength` kill switch), `ADVehicleCameraComponent`
(look-orbit state machine — accumulate → integrate → clamp → hold → delayed
return — riding on top of the velocity-follow yaw; mode persistence save/restore;
new public `ApplyLookInput`, `SetCameraMode`, `GetLookOrbitState`,
`OnCameraModeChanged`), `ADVehicleTypes.h` (+`FADVehicleLookInput` delegate),
`ADVehicleInputComponent` (+`LookDeadZone`/`LookSensitivity`, stick-only dead
zone, `OnLookInput` broadcast on Triggered + Completed, look Completed binding),
`AADVehicle` (look relay `HandleLookInput` → camera; HUD line shows orbit
yaw/pitch/held), docs (`CameraSystem.md` §2a/§2b, `InputMapping.md` look section).

### Decisions

| Decision | Choice | Why |
|---|---|---|
| Look consumption | Camera component via delegate; movement pipeline never reads it | Look was documented camera-only; keeps physics deterministic |
| Orbit math | Yaw/pitch offset state integrated per tick, clamped, riding on `DesiredYaw`/`ChasePitch` | Composes with (not fights) the velocity follow; follow lag keeps running underneath |
| Accumulator in front of tick | `ApplyLookInput` accumulates, tick consumes once | Stationary stick must stop orbiting (no re-integration); mouse deltas stay frame-safe |
| Mouse vs stick | Dead zone applies to the stick only; sensitivity to both | A dead zone on mouse deltas eats slow glances |
| Return behavior | Hold `LookReturnDelay` (0.75 s), then `FInterpTo` back | Snap-back feels wrong; forever-orbit blocks the follow cam |
| Mode persistence home | `UADGameUserSettings` (player preference), not vehicle data asset | Mode survives across vehicles/sessions; per-vehicle framing stays in `DA_Camera_*` |
| Settings stored as validated `uint8` | Typed cast lives in Presentation | Core→system include is forbidden by ProjectArchitecture §1; settings file must survive enum changes |
| Immediate save per mode change | `ApplySettings` override → `SaveSettings()` | Tiny rare write; a crash must not lose the choice |

### Deliberately not built

No settings UI (uses `SetCameraMode` when it exists), no look inversion
options, no orbit while in fixed modes, no per-vehicle mode memory, no
batched settings writes.

### Validation

Static: every new data-asset field read by C++ exists; new delegates declared
before use; all cross-component calls checked against headers; test component
uses `SetCameraMode` (no private access); includes explicit. No compiler on
this machine — first build on the UE 5.3 box gates Step 5 (same as Steps 2–4).

### Next step

Step 6 — UI foundations: speedometer/gear HUD (`Source/ApexDrive/UI/` model +
`WBP_` subclass) reading `UADVehicleTelemetryComponent`, plus a minimal
settings surface for camera mode. Also worth folding in: the pre-existing
dangling `UADVehicleInputComponent::OnResetToStartAction` declaration (declared
in Step 2, never defined/bound) — define it or remove it.

## [2026-09-09] Step 4 — Camera & Driving Feedback

### Built

**New:** `Source/ApexDrive/Presentation/` — `ADCameraTypes.h` (EADVehicleCameraMode),
`ADVehicleCameraDataAsset`, `ADVehicleCameraComponent` (spring arm + camera created at
runtime; modes ThirdPerson/CloseChase/Hood/Bumper/FirstPerson; velocity-look-ahead yaw,
speed FOV, sphere collision probe with smooth recovery, bounded tilts/shake,
accessibility-gated), `ADVehicleAudioDataAsset` + `ADVehicleAudioComponent` (2 persistent
loops + cooldown one-shots, rising-edge horn/brake/handbrake),
`ADVehicleFeedbackDataAsset` + `ADVehicleFeedbackComponent` (verified UE 5.3
`ClientPlayForceFeedback` asset path; churn-guarded continuous loops, landing detection
via wheel-contact state), `ADVehicleVFXComponent` (pooled wheel smoke + dust, brake-glow
and reverse lights, event spark bursts).

**Modified:** `AADVehicle` (owns the four presentation components; relays gear-change,
impact via new `FADVehicleImpactEvent`, camera cycle via existing `OnCameraAction`,
snap on reset; presentation debug line), `UADDeveloperSettings` (+2 accessibility
kill switches), `ApexDrive.Build.cs` (+`Niagara`).

### Decisions

- Camera math (bounded rotational wobble) instead of engine camera-shake assets —
  verified surface, data-driven amplitude, one accessibility switch.
- Vibration via `ClientPlayForceFeedback` asset path only — portable, no platform code;
  per-motor control documented as a future interface extension.
- Sound Cues over MetaSounds for Step 4 — sufficient and fully supported in 5.3.
- All four components tick only when configured; pools/loops created once.

### Validation

Static: all pawn→component calls cross-checked against headers; every data-asset field
read by C++ exists; single `GENERATED_BODY` per UCLASS; includes verified. No compiler
on this machine — first build on the UE 5.3 box gates Step 4.

### Next step

Step 5 — look-input camera orbit (`IA_VehicleLook` currently feeds state nothing reads),
then persistence of camera mode in player settings.

## [2026-09-09] Step 3 — Vehicle Movement & Handling

**Scope:** one test vehicle, enjoyable and predictable on the test track.
No traffic/missions/police/pedestrians/weather/streaming/customization/damage
visuals/multiplayer/AI.

### Built

- `ADVehicleTypes.h`: +`EADVehicleDriveType`, +`EADTransmissionType`,
  +`FADVehicleResetAction` delegate.
- `UADVehicleDataAsset`: full categorized handling config (mass/COM, engine,
  transmission incl. GearRatios array + drive type, steering curve, brakes,
  grip & assists, speed limits/engine braking, suspension for BP).
- `UADVehicleHandlingComponent` (NEW): speed-sensitive steering with response/
  return smoothing, traction control (driven-wheel slip clamp), ABS (skid-
  based brake bleed), stability assist (yaw-rate counter-steer), max-speed
  limiter, reverse-transition guard, development reset (spawn transform +
  physics zero + Chaos ResetVehicleState), wheel-state sampling for debug.
- `AADVehicle`: movement pipeline moved to a clean per-frame flow
  (sample wheels -> shape steering -> assists -> reverse state machine ->
  Chaos setters), reverse mode (S = brake then reverse when slow), R-key
  reset relay, expanded two-line debug overlay + debug drawing (forward,
  velocity, COM, steering arrows).
- `UADVehicleInputComponent`: +`IA_VehicleReset` (optional binding, R).
- Docs: HandlingProfiles.md (3 profiles + C++/Chaos split + API limitations),
  TestTrackSpec.md (gray-box layout), Step3_TestPlan.md (18 checks + targets).

### Decisions

| Decision | Choice | Why |
|---|---|---|
| Nested Chaos structs (EngineSetup etc.) | NOT written from C++ | Member names unverifiable in this environment (Epic GitHub is EULA-gated); BP-configured instead - documented in HandlingProfiles.md |
| Assists | Input-shaping (throttle/brake clamp, counter-steer) | Chaos pawn-level API exposes no per-wheel brake torque control; safest verified approach |
| Reverse | State machine: S = brake, reverse only when slow, W cancels | Prevents instant reverse at speed |
| Gear control | Chaos automatic (SetTargetGear(-1) only for reverse) | Spec says basic automatic, not a racing transmission |
| Assists off by default? | Per data asset (Sedan on, Muscle TC off) | Data-driven per profile |

### Validation

- [ ] Development Editor + Game compile clean
- [ ] 18 checks in Tests/Step3_TestPlan.md pass
- [ ] Debug overlay shows gear/RPM/assists; debug drawing gated by dev setting
- [ ] No per-frame log spam; important state changes only
- [ ] No traffic/mission/police/world systems added (review)

### Next step

Step 4 - camera system (follow cam + V-cycle modes) on the existing
IA_VehicleCamera extension point.

## [2026-09-09] Step 2 — Input System & Base Vehicle Framework

**Scope:** Enhanced Input collection + Chaos-based base vehicle. No traffic,
missions, police, damage, camera logic, UI, streaming, or multiplayer.

### Built

- `ADVehicleTypes.h`: `EADVehicleType` (Sedan/Sports/Muscle/Truck/Motorcycle),
  `FADVehicleInputState` (clamped), exit/camera multicast delegates.
- `UADVehicleDataAsset` (UPrimaryDataAsset): foundation handling fields; only
  Mass + response speeds are consumed by C++ now.
- `UADVehicleInputComponent`: Enhanced Input bindings, IMC add/remove, dead zone
  with rescaling, steering sensitivity, reset on unpossess (caches possessing
  controller because UnPossessed() fires after Controller is nulled).
- `UADVehicleTelemetryComponent`: velocity/acceleration (smoothed), speed in
  km/h, forward speed, IsMoving. Read-only.
- `AADVehicle : AWheeledVehiclePawn` (UE 5.3 verified base): input API
  (Set/Get/ResetVehicleInput, IsVehicleControlledByPlayer, GetVehicleSpeed,
  GetVehicleForwardSpeed, GetVehicleMovementComponent), per-frame smoothing of
  throttle/brake/steering into UChaosVehicleMovementComponent, Mass applied
  from data asset, OnExitVehicleRequested, debug overlay gated by
  UADDeveloperSettings::bShowDebugOverlays.
- `AADPlayerController`: PossessVehicle/ExitVehicle/GetPossessedVehicle; exit
  relay; still zero vehicle physics/input internals.
- Tests: `Source/ApexDrive/Tests/ApexDriveVehicleTests.cpp` (input clamping,
  reset, data-asset defaults, dead-zone math).
- Build: +EnhancedInput, +ChaosVehicles (private); .uproject enables
  ChaosVehiclesPlugin. ChaosVehiclesCore NOT required (verified: pawn-level
  usage does not need the solver internals module).
- Docs: Documentation/VehicleHandling/InputMapping.md (asset inventory,
  binding tables, dead-zone/sensitivity/smoothing layers),
  Documentation/VehicleHandling/BPTestVehicleSetup.md (editor wizard),
  Tests/Step2_TestPlan.md (3 automated + 12 manual checks).

### Decisions

| Decision | Choice | Why |
|---|---|---|
| Vehicle base class | AWheeledVehiclePawn (not AChaosWheeledVehicle) | Verified 5.3 API: the documented Chaos wheeled pawn is AWheeledVehiclePawn |
| ChaosVehiclesCore dependency | Not added | Pawn/movement usage only needs the ChaosVehicles module |
| Input ownership | Vehicle-owned component; controller only possesses/exits | Keeps controller reusable for on-foot + AI later |
| A/D as one steering action with Negate modifier | Matches Enhanced Input conventions; dead zone/sensitivity applied once in C++ |
| DefaultPawnClass | Left at ADefaultPawn; GameMode un-spectates players | Possession is a map flow (Level Blueprint calls PossessVehicle) until an enter/interact system exists |
| Physics tuning | Only Mass in C++; everything else stays BP/Chaos | No hardcoded handling values |

### Deliberately not built

No camera modes (extension point only), no enter/exit interaction volumes (E
only exits a possessed vehicle), no gear/engine tuning, no suspension tuning,
no damage, no audio, no AI driver.

### Validation

- [ ] Development Editor + Development Game compile clean (needs UE 5.3
      machine - no engine install on the build box used for Step 2)
- [ ] Automation tests pass (Window > Test Automation > ApexDrive)
- [ ] BP_TestVehicle possesses; throttle/brake/steering/handbrake reach the
      debug overlay; input clears on E
- [ ] Telemetry reports speed in km/h while driving
- [x] No vehicle input code in AADPlayerController (review)
- [x] No traffic/mission/police/UI code added (review)

### Next step

Step 3 - real Chaos vehicle configuration: wheel setup, steering angle from
MaxSteeringAngle, brake/handbrake strength mapping, first handling tuning pass
on L_TestTrack.

## [2026-09-09] Step 1 — Project Foundation & Source Control

**Scope:** Foundation only. No vehicles, traffic, missions, UI, or gameplay code.

### Built

- Folder skeleton: `Config/`, `Content/` (Core/Data·Interfaces·Events·Save·Debug,
  Gameplay, Vehicles, Traffic, Missions, World, Presentation, UI, Maps/TestTrack,
  Tests), `Source/ApexDrive/` (Core, Gameplay, Vehicles, Traffic, Missions, World,
  Presentation, UI, Tools), `Plugins/`, `Documentation/`, `Tests/`.
- Project files: `ApexDrive.uproject` (module `ApexDrive`, Enhanced Input enabled),
  `Config/DefaultEngine.ini` (Lumen+VSM+VT+TSR, Chaos substepping, ADGameMode/
  ADGameInstance registered), `DefaultGame.ini`, `DefaultInput.ini`.
- Build system: `Source/ApexDrive.Target.cs` + `Source/ApexDriveEditor.Target.cs`
  (`BuildSettingsVersion.V5`, `EngineIncludeOrderVersion.Unreal5_3`),
  `Source/ApexDrive/ApexDrive.Build.cs` (Core, CoreUObject, Engine, InputCore only).
- C++ classes: `UADDeveloperSettings` (Config=Game, DefaultConfig),
  `UADGameInstance`, `AADGameMode` (players start as spectators until vehicles
  exist), `AADPlayerController`.
- Logging: `LogApexDrive` declared in `Source/ApexDrive/ApexDrive.h`, defined in
  `ApexDrive.cpp`, used in module startup + all three runtime classes.
- Source control: `.gitignore` (generated dirs ignored; `Build/` deliberately
  tracked for the Windows icon), `.gitattributes` (LFS for uasset/umap/textures/
  meshes/audio/video/fonts, text normalization for code and ini).
- Documentation: ProjectArchitecture.md, CodingStandards.md, FolderStructure.md,
  DevelopmentLog.md, README.md.

### Decisions

| Decision | Choice | Why |
|---|---|---|
| C++/BP split | C++ = systems/contracts; BP = configuration, layout, tuning | C++ compiles and diffs cleanly; BP stays designer-owned |
| Data-driven design | UPrimaryDataAsset subclasses in Content/Core/Data | New vehicles/missions = new .uasset, no recompile |
| Modules | Single runtime module ApexDrive; folder-based structure | Splitting into real modules now would be overhead without consumers |
| GameMode | AGameModeBase (not AGameMode) | No match-state/restart machinery needed yet |
| Players start as spectators | bStartPlayersAsSpectators=true | No pawn exists yet; prevents spawning a floating default pawn |
| Rendering | Lumen + VSM + VT + TSR | UE 5.3 defaults tuned for large dynamic worlds |
| Physics substepping | On (4 substeps, 0.033 s cap) | Stability for fast, heavy vehicle actors |
| World Partition | Per-level, 512 m cells, streaming sources | No project-wide switch exists in 5.3; policy documented instead |
| Build settings | V5 + Unreal5_3 include order, pinned | Deterministic builds independent of engine patch |
| Git LFS | uasset/umap + imported binaries through LFS; code/ini as text | Keeps repo clones small, diffs clean |
| Build/ tracked | Icon + entitlement files are source artifacts | Ignoring Build/ would lose the Windows icon |

### Deliberately not built (per instructions)

No vehicle code, no traffic, no missions, no UI, no gameplay. `FADVehicleData`
and `EADVehicleType` appear in docs as naming examples only. GameMode leaves
`DefaultPawnClass` at the engine default; no Enhanced Input contexts pushed.

### Validation

- [ ] Project opens in UE 5.3 without errors
- [ ] Compiles clean (`Development Editor` + `Development Game`)
- [ ] GameInstance/GameMode/PlayerController log lines appear
- [ ] `LogApexDrive` visible in Output Log
- [ ] `git check-ignore` confirms generated dirs ignored
- [ ] Documentation present (this file + 3 Architecture docs + README)
- [ ] No vehicle/traffic/mission code exists anywhere in Source/ or Content/

### Next step

Step 2 — vehicle foundation: `EADVehicleType`, `FADVehicleData` as a
`UPrimaryDataAsset`, a data-driven vehicle pawn in `Source/ApexDrive/Vehicles/`,
and `L_TestTrack` in `Content/Maps/TestTrack/` (World Partition enabled, 512 m
cells).
