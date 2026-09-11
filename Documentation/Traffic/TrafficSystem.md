# ApexDrive - Traffic System (Step 6)

Status: Step 6 scope — road graph, traffic controller, traffic manager,
traffic lights, debug tooling. No police, no missions, no pedestrians.

## 1. Architecture

```
IADTrafficControllable (Core)            <- the ONLY vehicle-facing contract
  implemented by AADVehicle (Vehicles)     traffic uses; no layer violations
            ▲
            | commands (FADTrafficCommand)
UADTrafficControllerComponent (Traffic)  <- decides: lane, speed, stops
            ▲ agent views / registry
AADTrafficManager (Traffic)              <- owns population: spawn/despawn/
            ▲                                density/scheduling/debug
AADRoadGraph (Traffic)                   <- owns topology: nodes, segments,
            ▲                                lanes, adjacency, BFS routes
AADTrafficIntersection (Traffic)         <- signal groups; independent of
                                             vehicles (controllers poll it)
```

- Traffic never includes `Vehicles/`; vehicles never include `Traffic/`.
  The pawn gains nothing but an interface implementation (`Core/ADTrafficControllable.h`).
- Player vehicles are perceived through the same interface (no player-only hack, §20).
- Traffic pawns are ordinary `AADVehicle` Blueprint children; the driving
  brain (`UADTrafficControllerComponent`) is attached at spawn by the manager.

## 2. Road graph

| Type | What it is |
|---|---|
| `AADRoadNode` | Connection point; `bIsIntersection` + optional `IntersectionId` for wide junctions. |
| `AADRoadSegment` | Spline actor between two nodes; lane layout (`LanesPerDirection`, `bTwoWay`, `LaneWidthCM`), speed limit, district. Lanes are **derived** (no per-lane actors). |
| `FADLane` | Direction (along/against spline) + lane index from road center + lateral offset. |
| `AADRoadGraph` | Level registry; assigns stable ids 1..N (deterministic), builds adjacency, answers topology/route queries. |

Stable ids (`FADRoadNodeId` / `FADRoadSegmentId`) are plain ints assigned in
deterministic order — save-compatible (§30); no raw references persist.

Lane convention (right-hand traffic):
- `bAlongSpline = true` lanes sit on the spline's **right** (positive lateral offset).
- Lane 0 is nearest the road center; offsets: `(index + 0.5) * LaneWidthCM`.
- One-way segments (`bTwoWay = false`) have no lanes against the spline.

### Routing
- `FindRoute`: BFS over `(segment, direction)` states; deterministic (sorted
  expansion); `MapLaneForTurn` maps lanes per turn (left turns mirror the
  lane index). Step 6 uses BFS — small networks, correctness first. Dijkstra/A*
  with turn costs is the documented future upgrade.
- Wander mode: `PickRandomNext` when no route/destination exists.

## 3. Traffic lights

`AADTrafficIntersection` = one signal group. `ControlledNodes` lists the nodes
whose approaches share the phase (a wide junction lists several nodes — one
logical intersection). Cycle Red → Green → Yellow → Red; timings from the
config asset (per-junction overrides optional). `bEnableTrafficLights = false`
holds every group green.

Controllers poll `GetStateForNode(exitNode)` + `GetSecondsUntilNextChange()`
and plan stops with `ComfortableDecelerationCMs2` (`v = sqrt(2·a·d)` braking
curves); yellowProceed logic uses the same deceleration constant.

## 4. Traffic manager

- Density presets Low/Medium/High → target counts from config; absolute
  `MaxVehiclesHardCap` respected. `Density` is switchable at runtime (Test 7).
- Spawning: candidate lane points sampled from the graph, filtered by player
  distance band; weighted vehicle-class pick (`VehicleSet`); safety checks
  (`SpawnClearanceRadiusCM`, `DontSpawnIfColliding`); budget per update
  (`MaxSpawnsPerUpdate`).
- Despawning: distance from player (`DespawnDistanceCM`) + stale entries;
  destroy-based at Step 6, pooling-ready call structure (§17).
- Centralized update at `ManagerUpdateIntervalSeconds`; per-vehicle decision
  thinning for distant vehicles (`DistantUpdateDistanceCM` / `DistantUpdateDivisor`).

## 5. Controller behavior

- Lane following: pure-pursuit aim point at `LookAheadCM` + seeded per-vehicle
  lateral jitter (believability); P-steering through the pawn's own handling
  smoothing (no duplicated steering pipeline).
- Speed: lane limit × `TargetSpeedFactor` (capped by `TargetSpeedMaxKMH`),
  constrained by the vehicle ahead (time-gap rule) and lights.
- Following: nearest same-direction agent in a lateral corridor; gap =
  center distance − bounding radii; slowdown ramps with the gap deficit.
- Lights: stop planning in lane-space; standstill uses handbrake so the
  pawn's brake→reverse state machine never engages (documented coupling).
- Stuck recovery: `StuckTimeSeconds` below `StuckSpeedThresholdCMs` while
  wanting to move → `TrafficResetToLane` back onto the lane entry, cooldown
  `RecoveryCooldownSeconds`. Dead ends hold position (warn once).
- Intersection crossing at Step 6: lane continuity via lane-entry transform
  reset (teleport ≤ ~150 cm in the transition window). Free-form intersection
  driving is future work — documented as a known limitation.

## 6. Debug views (manager; all gated by bShowDebugOverlays)

| View | Shows |
|---|---|
| `bDrawRoadGraph` | Nodes (white spheres), centerlines (silver). |
| `bDrawLanes` | Direction arrows (green = with spline, orange = against) + `seg/dir/lane` labels. |
| `bDrawVehicles` | State pylon (red = stopped), telemetry text (state, seg/lane, speed→target, gap, route). |
| `bDrawIntersections` | Phase spheres + countdown at each controlled node. |
| `bDrawSpawnZones` | Candidate spawn points (green), despawn radius circle (blue). |

Stats line: `[ApexTraffic] active / target | spawned | despawned | recovered`.

## 7. Editor setup (test level)

1. Road graph: place `AADRoadNode` actors at junctions/ends; place
   `AADRoadSegment` actors per road section, shape `CenterSpline`, assign
   Start/End nodes; set lanes/speed/one-way per road.
2. Intersections: at junction nodes, add `AADTrafficIntersection`, assign the
   node(s) to `ControlledNodes`, set `bIsIntersection` on the nodes.
3. Traffic: place one `AADTrafficManager`, assign `TrafficConfig`
   (`DA_Traffic_Default`), pick density. Create `BP_` children of `AADVehicle`
   for the `VehicleSet` (Sedan/Sports/Truck classes).
4. Vehicle setup details: `Documentation/VehicleHandling/BPTestVehicleSetup.md`
   (same Chaos wheel/differential steps per vehicle BP).

## 8. Known limitations (Step 6)

- Intersection crossing uses lane-entry resets, not free-form turning arcs.
- One-signal-per-group: no progressive green waves (per-node offsets) yet.
- Spawn quality depends on hand-placed graph coverage near the player.
- No wake/sleep LOD beyond update thinning; physics still ticks for all.
- Route search is BFS (fine at this network size); re-run cost is bounded
  by `MaxSteps`.
