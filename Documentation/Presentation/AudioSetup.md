# Vehicle Audio Setup (Step 4)

The audio system (`UADVehicleAudioComponent`) reads telemetry + input and
modulates two persistent loops; everything else is cooldown-guarded one-shots.
It plays whatever `USoundBase` assets you assign — placeholders are fine.

## 1. Design rules

- Engine + wind are created **once** in BeginPlay as `UAudioComponent`s and
  modulated per tick (pitch/volume). No components are spawned per frame.
- One-shots (slip, brake, handbrake, horn, gear, collision) go through
  `UGameplayStatics::PlaySoundAtLocation` with `OneShotCooldown` (default 0.5 s).
- Sound Cue approach, not MetaSounds, for Step 4: simpler, fully supported in
  UE 5.3, and enough for layered loops. MetaSounds migration is a later,
  optional upgrade.

## 2. Manual asset creation (editor)

Placeholder loop, no external files needed:

1. `Content/Presentation/Audio/Loops/` → create **Sound Cue**
   `SC_EngineLoop_Test`.
2. Add a **Wave Player** with any short engine-ish wav (or a placeholder tone
   wav), then a **Looping** node into the output. Cue loops forever.
3. Duplicate → `SC_WindLoop_Test` with filtered noise/whoosh.

One-shot placeholders: create simple Sound Cues (single Wave Player, no
looping) for `SC_TireSlip`, `SC_Brake`, `SC_Handbrake`, `SC_Horn`,
`SC_GearShift`, `SC_Collision`, `SC_Reverse`.

## 3. Data asset wiring

1. `Content/Presentation/Audio/` → **Data Asset** →
   `UADVehicleAudioDataAsset` → name `DA_Audio_Default`.
2. Assign: `EngineLoop` = `SC_EngineLoop_Test`, `WindLoop` =
   `SC_WindLoop_Test`, and the seven one-shot slots.
3. Open `BP_TestVehicle` → `VehicleAudioComponent` → **AudioData** =
   `DA_Audio_Default`.

Tuning reference (all in the data asset):

| Field | Meaning |
|---|---|
| `EngineMinPitch` / `EngineMaxPitch` | pitch lerp bounds across RPM |
| `EnginePitchMaxRPM` | RPM mapping to `EngineMaxPitch` (match vehicle MaxRPM) |
| `WindFullVolumeSpeedKMH` | speed at which wind loop hits full volume |
| `SlipTriggerThreshold` | driven-wheel slip (0..1) that retriggers slip sound |
| `OneShotCooldown` | global retrigger guard for one-shots |
| `MasterVolume` | master scalar for loops + one-shots |

## 4. Events and where they come from

| Sound | Trigger | Source |
|---|---|---|
| Engine loop | always (volume/pitch by RPM+throttle) | telemetry + pawn `GetEngineRPM` |
| Wind loop | volume by speed | telemetry |
| Tire slip | slip ≥ threshold (cooldown) | handling debug snapshot |
| Brake | rising edge of brake input | input component |
| Handbrake | rising edge of handbrake input | input component |
| Horn | rising edge of horn input | input component |
| Gear shift | pawn gear-change relay | `AADVehicle` |
| Collision | pawn impact relay, louder scale | `AADVehicle::OnImpact` |

Not wired yet (documented extension points): tire-roll loop, reverse sound
(`ReverseSound` slot exists; hook when reverse-mode notification is added),
surface-type variation.
