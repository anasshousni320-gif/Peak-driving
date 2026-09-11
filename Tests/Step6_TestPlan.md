# ApexDrive - Step 6 Test Plan (Traffic System)

Automated: `ApexDrive.Traffic.*` in `Source/ApexDrive/Tests/ApexDriveTrafficTests.cpp`
(world-free: turn math, lane math, id semantics, command clamping, config sanity).

Manual checks below run in `L_TrafficTest` (setup: Documentation/Traffic/TrafficSystem.md §7).
Enable debug with `UADDeveloperSettings.bShowDebugOverlays` + manager view flags.

| # | Check | Target | Notes |
|---|---|---|---|
| 1 | Graph finalizes without errors | Log: "Road graph finalized: N nodes, M segments"; ids 1..N, no warnings | open Output Log, filter LogADTraffic |
| 2 | Traffic spawns on lanes | Vehicles appear on green/orange lane arrows, aligned with lane direction | bDrawLanes + bDrawVehicles |
| 3 | Single vehicle lane following | Smooth lane tracking through curves; no zig-zag; steering stays small on straights | Test 1 |
| 4 | Speed conforms to limits | Speed ≈ lane limit × factor (watch the telemetry text) | |
| 5 | No immediate collisions (multi-vehicle) | 10+ vehicles, 2 min: no inter-traffic crashes at spawn | Test 2 |
| 6 | Following distance maintained | Gap never below MinFollowingGapCM at speed; slows before reaching leader | Test 3 |
| 7 | Leader stops, queue forms | Queue compacts to ~MinFollowingGapCM; accelerates again when leader moves | |
| 8 | Red light stop | Vehicle decelerates smoothly, stops ≥ ~1 m before node sphere, holds | Test 4; bDrawIntersections |
| 9 | Green light proceed | Accelerates through within ~1 s of green; no stop-and-go stutter | |
| 10 | Yellow decision | Either stops comfortably or proceeds — never brakes violently | |
| 11 | Intersection turns valid | Turn uses mapped lane; route continues on the next segment | Test 5; bDrawVehicles |
| 12 | No wrong-way entries | Against-spline lanes never entered from a forward approach | bDrawLanes |
| 13 | Player perceived as vehicle | Traffic brakes for the player's car; no teleport/recovery spam when blocking | Test 6 |
| 14 | Recovery works | Park player across a lane > StuckTimeSeconds → traffic snaps to lane entry, continues, cooldown holds | |
| 15 | Density Low/Medium/High | Active count converges to each target (stats line) | Test 7 |
| 16 | Despawn at distance | Drive away > DespawnDistanceCM → count drops; no accumulation (Test 8) | bDrawSpawnZones |
| 17 | Level restart | PIE restart: graph re-ids identically, traffic respawns, no stale refs/errors | Test 9 |
| 18 | Performance | ≥ 60 FPS with 20 vehicles on reference PC; thinning reduces distant update cost | Test 10; `stat unit`, `stat game` |
| 19 | Debug overhead off by default | bShowDebugOverlays off → no DrawDebug cost, no on-screen text | |
| 20 | No player input coupling | Traffic moves with player pawn unpossessed (AI drives); no IMC bindings involved | review + observe |
