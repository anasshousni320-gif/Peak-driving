# ApexDrive — Test Track Specification (Step 3)

Map name: **`Map_TestTrack`** (note: spec says Map_TestTrack; the Content path
used in Step 2 docs was `L_TestTrack` — pick `L_TestTrack` to stay consistent
with `Documentation/Architecture/CodingStandards.md` and update this doc if
renaming). Location: `Content/Maps/TestTrack/`. Gray-box only: gray floor,
white lane markings via meshes or decals, no art.

## Layout (top view, start facing +X)

```
Start/Spawn ──► Acceleration Lane (300 m straight)
                     │
               Braking Zone (marker boards at 50/100/150 m after a 100 km/h entry)
                     │
               Slalom (6 cones, 25 m spacing)
                     │
         ┌── Tight Corner (r ≈ 15 m, 90°) ──┐
         │                                   Wide Corner (r ≈ 60 m, 90°)
         └◄── Hairpin (180°, entry ≈ 60 km/h) ┘
                     │
               Ramp (10° incline, 20 m, drop-off)
                     │
               Return Lane ──► Start
```

## Required elements

| Element | Requirement |
|---|---|
| Acceleration lane | 300 m straight, 12 m wide |
| Braking zone | Entry marker at "100 km/h point", distance boards 50/100/150 m |
| Slalom | 6 cones, 25 m apart, 10 m lane |
| Tight corner | 90°, radius 15 m — low-speed steering check |
| Wide corner | 90°, radius 60 m — high-speed stability check |
| Hairpin | 180°, r ≈ 10 m, entry marker at 60 km/h |
| Ramp | 10°, 20 m long, drop on far side — suspension/airtime check |
| Surfaces | 2 physical materials (asphalt vs. painted/low-grip patch) if practical |
| Reset location | BP_TestVehicle spawn transform (reset returns here) |
| Measurement markers | Numbered distance boards along accel/brake lanes |
| Camera spawn point | Player Start beside the vehicle (spectate view until camera system exists) |

## Setup notes

- Floor: single large plane or 512³ gray boxes; World Partition enabled
  (512 m cells) so the map needs no conversion later.
- Cones/boards: static meshes, no physics (vehicles can knock real cones later).
- Physical materials: `PM_Asphalt` (friction ~1.0), `PM_Paint` (~0.6) on the
  braking-zone patch — gives ABS/TC something to show.
- Level Blueprint: BeginPlay → Cast to `AADPlayerController` →
  `PossessVehicle(BP_TestVehicle)` (as in Step 2).
