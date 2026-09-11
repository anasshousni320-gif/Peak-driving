# ApexDrive — First Playable City District (Step 7)

Status: content plan + C++ support actors complete; the level itself is built
in the Unreal Editor on the UE 5.3 box. Construction steps below are exact.

---

## 1. Goal

One small playable district (~360 m × 280 m) proving Steps 1–6 together:
spawn in the garage → drive → traffic → signalized intersections → different
environments → back to start. This is a world slice, not a city.

## 2. Areas

| Area | Location (block) | Content |
|---|---|---|
| **A — Main Road** | Y=240 corridor (N1–N2–N3) | 2×2-lane street, 50 km/h, all junctions signalized |
| **B — Secondary streets** | Market St (X=60), Garage Dr (X=180), Oak Ave (X=300), Central St (Y=140) | 1×1-lane streets, 40 km/h, signalized; street parking bays on Central |
| **C — Garage** | Block X 60–180, Y 60–140 | Garage building, vehicle pad, driveway to Garage Dr; spawn/reset landmark |
| **D — Industrial** | Dock Rd (Y=60) + block X 180–300, Y 60–140 | Warehouses, loading bays, barriers, wider curb cuts |
| **E — Exits** | Road gaps past N1 (west), N3 (east), N7 (west Dock), N9 (east Dock) | **No road geometry.** Marked + labeled connection points where future districts attach |

Exits are deliberately geometry-free: a stub road would dead-end the traffic
graph (Step 6 holds + warns on `bDeadEnd`). Traffic always has a turn
available inside the district; future districts simply extend segments beyond
N1/N3/N7/N9.

## 3. World / level structure

**One persistent level, World Partition OFF** (`Documentation/Architecture/
ProjectArchitecture.md` §8): a ~360 m block gains nothing from 512 m cells
but pays conversion/cook overhead. Actor groups keep it reviewable; WP
conversion is lossless later.

Map: `Content/Maps/City/L_FirstDistrict` (groups = outliner folders):

| Group | Contents |
|---|---|
| `Roads_Graph` | `AADRoadGraph` (single instance), 9 `AADRoadNode`, 12 `AADRoadSegment` |
| `Roads_Visual` | road/sidewalk/intersection meshes (spline meshes follow segment splines) |
| `Traffic` | `AADTrafficManager` + 9 `AADTrafficIntersection` |
| `Buildings` | garage, warehouses, commercial blocks (simple box collision) |
| `Environment` | props, lights, barriers, parking bays |
| `Gameplay` | `ADDistrictPlayerStart` (garage pad), surface-registrar controller actor |
| `World_Debug` | `ADDistrictBounds` volumes (district + 4 exits) |
| `Lighting` | DirectionalLight (Stationary), SkyAtmosphere, VolumetricClouds, SkyLight, light fog |

## 4. Road network (authoring table)

Coordinates in meters (X east, Y north, Z=0). **All splines drawn in the
listed direction** (right-hand traffic derives correct lane sides from spline
direction). All nodes `bIsIntersection = true`.

### Nodes (9)

| Node | Position | Notes |
|---|---|---|
| N1 | (60, 240) | Main × Market |
| N2 | (180, 240) | Main × Garage Dr |
| N3 | (300, 240) | Main × Oak |
| N4 | (60, 140) | Central × Market |
| N5 | (180, 140) | Central × Garage Dr |
| N6 | (300, 140) | Central × Oak |
| N7 | (60, 60) | Dock × Market |
| N8 | (180, 60) | Dock × Garage Dr |
| N9 | (300, 60) | Dock × Oak |

### Segments (12)

| Segment | From → To (spline dir) | Lanes/dir | Two-way | Limit | District |
|---|---|---|---|---|---|
| Main_W | N1 → N2 | 2 | yes | 50 | `MainStreet` |
| Main_E | N2 → N3 | 2 | yes | 50 | `MainStreet` |
| Market_N | N1 → N4 | 1 | yes | 40 | `Commercial` |
| Market_S | N4 → N7 | 1 | yes | 40 | `Commercial` |
| GarageDr_N | N2 → N5 | 1 | yes | 40 | `Commercial` |
| GarageDr_S | N5 → N8 | 1 | yes | 40 | `Commercial` |
| Oak_N | N3 → N6 | 1 | yes | 40 | `Commercial` |
| Oak_S | N6 → N9 | 1 | yes | 40 | `Commercial` |
| Central_W | N4 → N5 | 1 | yes | 40 | `Commercial` |
| Central_E | N5 → N6 | 1 | yes | 40 | `Commercial` |
| Dock_W | N7 → N8 | 1 | yes | 40 | `Industrial` |
| Dock_E | N8 → N9 | 1 | yes | 40 | `Industrial` |

`LaneWidthCM = 350` everywhere. Leave every other property default
(`AllowedVehicleTags` empty, `IntersectionId` 0 — single-node junctions).

### Signals (9 groups)

One `AADTrafficIntersection` per junction (`ControlledNodes` = the one node);
timings from `DA_Traffic_District` (defaults; no per-junction overrides
needed). Checkerboard stagger via `InitialPhase` so N-S and E-W flow
alternates:

| Junction | InitialPhase |
|---|---|
| N1, N3, N5, N7, N9 | **Red** |
| N2, N4, N6, N8 | **Green** |

## 5. C++ support actors (new in Step 7)

| Actor/Component | Layer | Purpose |
|---|---|---|
| `ADDistrictPlayerStart` (`Source/ApexDrive/Gameplay/`) | Gameplay glue | Garage pad: spawns/accepts the possessable vehicle, auto-possesses the local player (retry loop), destroys the GameMode's default pawn, `ResetVehicleToGarage()` full reset, debug draw. Replaces the test track's Level-Blueprint glue with reusable code. |
| `ADDistrictBounds` (`Source/ApexDrive/World/`) | World | Named rectangular district/exit volumes; `IsPointInside`, `FindDistrictAtPoint`; boundary debug draw. |
| `UADDistrictSurfaceComponent` (`Source/ApexDrive/World/`) | World | Registers district physical materials → `EADSurfaceType` (the registrar `ADSurfaceTypes.h` anticipated). Telemetry ground readout works district-wide. |

Also removed: the dangling `UADVehicleInputComponent::OnResetToStartAction`
declared in Step 2, never defined or bound (documented leftover in the dev
log). No behavior change — it was unreachable.

## 6. Editor construction guide

### 6.1 Level shell
1. `File > New Level > Basic`, save as `Content/Maps/City/L_FirstDistrict`.
   Do **not** enable World Partition.
2. Create the outliner groups from §3.

### 6.2 Road graph
3. Place 9 `AADRoadNode` at the §4 positions (Z=0).
4. Place 12 `AADRoadSegment`; set `StartNode`/`EndNode`; shape each spline as
   a straight 2-point spline **in the listed direction**; set lanes/limit/
   district from §4.
5. Place **one** `AADRoadGraph` anywhere (e.g. origin). It finalizes ids and
   adjacency at runtime; nothing to configure.
6. Verify with the manager debug (§8): 9 nodes, 12 segments, no orphan nodes.

### 6.3 Traffic
7. Place `AADTrafficManager`; assign `DA_Traffic_District` (duplicate of the
   test-track asset; Medium target ≈ 10, hard cap ≈ 24).
8. Place 9 `AADTrafficIntersection`; wire `ControlledNodes`; set the §4
   stagger; leave overrides 0.

### 6.4 Gameplay
9. Place `ADDistrictPlayerStart` on the garage pad (~110, 100, floor Z),
   facing the driveway exit (south, toward Garage Dr). Assign
   `VehicleClass = BP_TestVehicle` (or a district BP child).
10. Add an empty controller actor in `Gameplay`; add
    `UADDistrictSurfaceComponent`; assign the district road + sidewalk
    physical materials (`Asphalt` for road, `Gravel` for parking/loading
    bays — only materials the meshes actually use).

### 6.5 Environment
11. Road/sidewalk meshes: spline meshes along segment splines or static
    strips; keep road surfaces at Z=0 (node positions assume it).
12. Buildings: simple box collisions; keep intersections ±12 m clear of
    collision. Garage: recognizable entrance facing the pad; interior not
    needed (future integration point).
13. Markings/signage: lane-line decals (Main Rd center double line, edge
    lines), crosswalk decals at all 9 junctions, speed-limit signs
    (50 Main / 40 secondary), district-boundary signs at exits, stop-line
    decals ~1.5 m before each junction box on signalized approaches.
14. Props: streetlights (no functional lighting needed at noon), barriers at
    Dock loading bays, vegetation inside blocks, parking bays on Central.

### 6.6 Lighting
15. DirectionalLight intensity ~10 lux-class noon setup, Stationary or
    Dynamic (Lumen handles both); SkyAtmosphere + VolumetricClouds +
    SkyLight (Real Time Capture optional); light height fog for depth.
    Visibility target: readable roads/junctions/traffic (Step 7 §15). Full
    day/night belongs to Step 11.

### 6.7 Collision checklist
- Roads/sidewalks: `BlockAll` (default simple collision).
- Curbs: 12 cm max height so the car mounts them without physics spikes.
- Buildings/warehouse walls: simple box collision (never complex-as-simple
  on large meshes).
- Barriers/props: simple collision; small props may be `NoCollision` when
  visually off-road.

## 7. Traffic integration notes

- The manager spawns ahead of/behind the **player**, so the district feels
  populated as you move; despawn at 250 m (config) keeps counts bounded.
- Traffic never enters the garage driveway or block interiors: those have no
  graph segments.
- Speed limits ride on segments (data); the config's `TargetSpeedFactor`
  scales cruise below the limit.
- If a Step 6 bug surfaces in the district, fix the smallest system, then
  re-run the `L_TestTrack` Step 6 plan — no hidden regressions.

## 8. Debug tools

Gate everything with `Edit > Project Settings > Game > ApexDrive >
Show Debug Overlays`, then per-view:

| What | Toggle |
|---|---|
| Road graph (nodes/segments/ids) | `AADTrafficManager > Draw Road Graph` |
| Lanes (paths/ids/direction) | `Draw Lanes` |
| Vehicles (route/target/gap) | `Draw Vehicles` |
| Intersections (turns/phase) | `Draw Intersections` |
| Spawn/despawn zones | `Draw Spawn Zones` |
| District + exit boundaries | `ADDistrictBounds > Draw Debug` (each volume) |
| Garage pad/exit heading | `ADDistrictPlayerStart > Draw Debug` |

Traffic telemetry (per vehicle state/lane/speed/route) prints through the
manager's `GetStats` + vehicle telemetry views as in Step 6.

## 9. Performance budget (verify on the editor box)

| Scenario | Target | Measured |
|---|---|---|
| Empty district, player only | ≥ 60 FPS | NOT VERIFIED — REQUIRES UE 5.3 EDITOR |
| Medium traffic (~10 vehicles) | ≥ 60 FPS | NOT VERIFIED |
| High traffic (hard cap ~24) | ≥ 30 FPS, no physics warnings | NOT VERIFIED |

Capture with `stat fps`, `stat unit`, `stat gpu`, `stat game`, `stat
physics`, `stat memory` per scenario into `Tests/Step7_TestPlan.md` results.
