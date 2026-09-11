# Vehicle VFX Setup (Step 4)

`UADVehicleVFXComponent` is pooled and telemetry/event-driven: 4 wheel smoke
emitters + 1 dust emitter are created once in BeginPlay and toggled via
`SetActive` — nothing spawns per frame. The only spawned effect is the
collision spark burst (event-driven, auto-destroying, rare by design).

## 1. Manual asset creation (editor)

`Content/Presentation/VFX/` (create placeholder Niagara systems; final art
replaces them 1:1 later):

| Asset | Type | Emitter user parameters required |
|---|---|---|
| `NS_VehicleTireSmoke` | Niagara System | float `User.Intensity` (0..1) scales spawn rate/opacity |
| `NS_VehicleDust` | Niagara System | float `User.Intensity` |
| `NS_CollisionSparks` | Niagara System | none (one-shot burst) |

Minimal placeholder recipe: niagara system → sprite renderer, one spawn-rate
emitter, multiply spawn rate and color alpha by `User.Intensity` in a
`Dynamic Material Parameter`/`Scale Color` module. Reuse engine templates
("Fountain"/"Sparks") renamed — placeholders only.

## 2. Wiring

`BP_TestVehicle` → `VehicleVFXComponent`:
- **TireSmokeSystem** = `NS_VehicleTireSmoke`
- **DustSystem** = `NS_VehicleDust`
- **CollisionSparksSystem** = `NS_CollisionSparks`

Null systems are legal: each feature silently disables (documented in the
component header).

## 3. Behavior map (what drives what)

| Effect | Driver | Rule |
|---|---|---|
| Wheel smoke | driven-wheel slip (handling snapshot) | slip > 0.35 and speed > 2 km/h |
| Dust | speed + off-throttle placeholder rule | > 25 km/h, throttle < 0.2 |
| Brake glow light | brake input (smoothed intensity) | brake > 0.1 |
| Reverse light | `AADVehicle::IsInReverseMode()` | binary |
| Collision sparks | `AADVehicle::OnImpact` relay | event-driven burst at hit point |

Light templates (headlight/taillight assemblies) are placeholders placed by
the component; real light rigs come with real vehicle meshes in a later step.

## 4. Performance notes

- Pooled emitters are attached to the vehicle root; wheel positions are set
  from fixed gray-box offsets (FL/FR/RL/RR) — swap to real socket lookups when
  the placeholder mesh is replaced.
- `User.Intensity` is only pushed when the value changes materially; inactive
  emitters are deactivated (Niagara cost ≈ 0 when inactive).
- Debug overlay is gated by `UADDeveloperSettings::bShowDebugOverlays`.
