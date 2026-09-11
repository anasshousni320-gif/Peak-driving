# ApexDrive - Project Architecture

ApexDrive is a long-term, open-world driving game built on **Unreal Engine 5.3**, with
**C++ as the gameplay language** and **Blueprints for configuration and designer
workflows**. PC is the first target platform. This document is the reference for how
the project is structured and how systems are allowed to talk to each other.

Status: foundation step (Step 1). Vehicles, traffic, missions, UI and gameplay do
not exist yet by design.

---

## 1. Layer model

The project follows a three-layer model. Dependencies point **downward only**:

```
┌─────────────────────────────────────────────────────────┐
│  Systems layer   (Vehicles, Traffic, Missions, Police,  │
│                   Weather, UI, Presentation)            │
│  - Feature code and assets, grouped by system          │
│  - May depend on Core, never on each other directly    │
├─────────────────────────────────────────────────────────┤
│  Gameplay glue   (Gameplay folder: rules, flow,        │
│                   spawning orchestration)               │
│  - Coordinates systems through interfaces/events       │
├─────────────────────────────────────────────────────────┤
│  Core layer      (Core folder: module, GameInstance,   │
│                   GameMode, PlayerController, logging, │
│                   interfaces, events, save shell)      │
│  - Depends only on engine modules                      │
└─────────────────────────────────────────────────────────┘
```

Rules that follow from this:

- `Core/` never includes headers from system folders (Vehicles, Traffic, ...).
- System folders may include `Core/` headers.
- System folders must not include each other's headers directly; they
  communicate through interfaces, events, or a gameplay-glue coordinator.
- `Gameplay/` is the only place allowed to know about several systems at once
  (orchestration), and even there the coupling is through interfaces.

## 2. Folder responsibilities

### Source (C++)

| Folder | Responsibility |
|---|---|
| `Source/ApexDrive/` | Module root: `ApexDrive.h/.cpp` (module API, `LogApexDrive`, primary game module), `ApexDrive.Build.cs`. |
| `Source/ApexDrive/Core/` | Engine-facing foundation classes: `UADGameInstance`, `AADGameMode`, `AADPlayerController`, `UADDeveloperSettings`. Later: interfaces, events, save shell, debug helpers. |
| `Source/ApexDrive/Gameplay/` | Cross-system orchestration: game flow, rules, spawn coordination. Exists to keep systems decoupled from each other. |
| `Source/ApexDrive/Vehicles/` | Vehicle simulation and control (future). |
| `Source/ApexDrive/Traffic/` | Traffic simulation and spawning (future). |
| `Source/ApexDrive/Missions/` | Mission state machines, objectives, triggers (future). |
| `Source/ApexDrive/World/` | World partition helpers, streaming, world services (future). |
| `Source/ApexDrive/Presentation/` | Audio, VFX, camera systems (future). |
| `Source/ApexDrive/UI/` | C++ UI models/widgets foundations (future). |
| `Source/ApexDrive/Tools/` | Editor-only utilities, factories, validators (future; guarded by `#if WITH_EDITOR` / `WITH_EDITORONLY_DATA`). |

### Content (assets)

| Folder | Responsibility |
|---|---|
| `Content/Core/` | Foundation assets shared by everything. |
| `Content/Core/Data/` | **Data assets** (`UPrimaryDataAsset` subclasses): vehicle definitions, tuning tables, spawn sets. This is the single source of designer truth. |
| `Content/Core/Interfaces/` | Blueprint Interface assets mirroring C++ interfaces. |
| `Content/Core/Events/` | Global event/broadcast assets and gameplay-message tags. |
| `Content/Core/Save/` | SaveGame Blueprint shells and data layouts. |
| `Content/Core/Debug/` | Debug widgets, console-command wrappers, debug maps. |
| `Content/Gameplay/`, `Content/Vehicles/`, `Content/Traffic/`, `Content/Missions/`, `Content/World/`, `Content/Presentation/`, `Content/UI/` | Assets owned by the matching C++ system. Mirrors `Source/` 1:1. |
| `Content/Maps/TestTrack/` | Test levels (Steps 2-6 iteration maps). |
| `Content/Maps/City/` | Playable city maps. First: `L_FirstDistrict` (Step 7, see `Documentation/World/DistrictPlan.md`). |
| `Content/Tests/` | Automation assets (functional tests, test maps for systems). |

### Other top-level folders

| Folder | Responsibility |
|---|---|
| `Config/` | Committed `.ini` settings (engine, game, input). Single source for project-wide settings. |
| `Plugins/` | Project plugins. Empty by default; third-party plugins must be justified in `Documentation/DevelopmentLog/DevelopmentLog.md`. |
| `Documentation/` | Architecture, game design, vehicle handling, mission design, dev log. Markdown, committed. |
| `Tests/` | Non-asset tests: C++ automation specs land in `Source/` (mirrored here for CI scripts), plus test tooling docs. |

## 3. C++ vs Blueprint responsibilities

| Concern | Lives in C++ | Lives in Blueprint |
|---|---|---|
| Game loop-relevant simulation (vehicle physics, traffic logic) | Yes - always | No |
| Core class skeletons (GameInstance, GameMode, PlayerController, Pawns) | Yes - C++ base classes | Only as `BP_` subclasses for configuration |
| Data definitions (struct layout, enum values, interface contracts) | Yes - USTRUCT/UENUM/UINTERFACE | No |
| Content data (tuning values, vehicle stats, spawn tables) | No | Yes - as Data Assets the designers can edit |
| Ability/mission wiring, feedback, one-off sequences | Only their hooks | Yes - acceptable |
| UI layout and animation | Model/data classes only | Yes - widgets, animation, navigation |
| Level-specific setup (lights, splines, triggers) | No | Yes - level Blueprints are allowed for level-only glue |
| Exposed tuning knobs on C++ classes | - | Yes - `UPROPERTY(EditAnywhere, Category=...)` |

The pattern to remember: **C++ defines types and behavior; Blueprints and Data
Assets define instances and values.** Designers should never need a C++ change
to retune a car; programmers should never hardcode a tuning value.

## 4. How gameplay systems communicate

Allowed mechanisms, in order of preference:

1. **Data Assets (`UPrimaryDataAsset`)** - static, designer-authored input to a
   system. A system reads data; it never reaches into another system's actors
   to pull values.
2. **Interfaces (`UInterface`)** - ask-and-answer communication.
   `Source/ApexDrive/Core/Interfaces/` will hold contracts such as
   `IIDamageable` or `IADTrafficAgent`. Callers depend on the interface, not on
   the implementing class.
3. **Events / gameplay messages** - announce-and-react communication for
   decoupled notification (e.g. "mission started", "vehicle destroyed").
   Producers and consumers both depend only on the event contract.
4. **Gameplay-glue coordinator** - the last resort for orchestration that
   genuinely needs several systems; lives in `Source/ApexDrive/Gameplay/`.

Forbidden:

- Direct header includes between system folders (Vehicles → Traffic etc.).
- Singletons reached from anywhere (except engine-provided accessors).
- Calling up the layer stack (Core may not know about systems).

## 5. Why data-driven design

- **Retuning without recompiles.** Handling curves, spawn tables, mission
  parameters live in `Content/Core/Data` as `UPrimaryDataAsset` subclasses.
  Designers iterate in minutes, not build cycles.
- **Diffable content.** A car rebalance is a one-line asset change in Git LFS
  review terms; no code churn, no merge pain in C++ files.
- **Moddability and testing come free.** Test vehicles and test missions are
  just additional data assets; automation can load synthetic data sets.
- **Hardcoding is a long-term tax.** A vehicle type added in code multiplies
  cost with every consumer; a new data asset costs nothing.

Concrete rule: any value a designer might tune twice belongs in a Data Asset,
not in a C++ literal. C++ defines the `UDataAsset` subclass and the logic that
consumes it; nothing else.

## 6. Why systems avoid direct dependencies

- **Replaceability.** The vehicle simulation will be replaced/reworked at least
  once in a project this long. If traffic calls vehicle code directly, every
  rework breaks traffic. Through an interface, traffic survives untouched.
- **Parallel work.** Decoupled modules let a solo developer (or a small team)
  work on missions without traffic changes compiling under them.
- **Testability.** Systems that depend on interfaces can be driven by test
  doubles in automation; systems that depend on concrete classes cannot.
- **Compile times scale.** Thin, well-partitioned dependencies keep incremental
  builds fast for the whole project's lifetime.

## 7. How future modules fit in

Each future system lands as the same shape: a C++ folder under
`Source/ApexDrive/<System>/`, a Content folder under `Content/<System>/`,
Data Assets under `Content/Core/Data`, an interface contract in Core when other
systems must talk to it, and events when it must announce things.

| Future module | C++ home | Content home | Talks to others via |
|---|---|---|---|
| Vehicles | `Source/ApexDrive/Vehicles/` | `Content/Vehicles/` | `FADVehicleData`/`EADVehicleType` data assets; `IVehicle*` interface |
| Traffic | `Source/ApexDrive/Traffic/` | `Content/Traffic/` | Vehicle interface (agents), world streaming service |
| Missions | `Source/ApexDrive/Missions/` | `Content/Missions/` | Events ("mission started/completed"), data assets for objectives |
| Police | `Source/ApexDrive/Missions/` initially (pursuit logic), split out later if it grows | `Content/Missions/` | Events + vehicle interface |
| Weather | `Source/ApexDrive/World/` | `Content/World/` | Events ("weather changed"); consumers (handling, audio) subscribe |
| Save/Load | `Source/ApexDrive/Core/Save/` | `Content/Core/Save/` | Systems implement a save interface; a GameInstance subsystem serializes |
| UI | `Source/ApexDrive/UI/` | `Content/UI/` | Events and interfaces only; UI never pushes into systems |

Nothing in this document changes at Step 1: today only `Core/` exists, and that
is correct.

## 8. World Partition strategy (preparation)

- All future shipping levels are created with **World Partition enabled**
  (`File > New Level > Basic` then enable World Partition in World Settings),
  cell size **512 m** as the practical default for a driving game.
- The drivable map will be one persistent level plus streamed Data Layers for
  gameplay regions (highway zone, city zone, ...), keeping the single large map
  manageable in version control.
- One-mesh-per-actor is banned in partitioned levels; use instanced/HISM
  workflows and Nanite meshes so cell file counts stay reviewable.
- The small `Content/Maps/TestTrack/L_TestTrack` map does **not** need World
  Partition; keep the iteration loop fast there.
- `L_FirstDistrict` (Step 7) also ships **without** World Partition: one
  ~300 m block gains nothing from 512 m cells but pays the conversion/
  cooking overhead. It was structured as a single persistent level with
  clearly separated actor groups (roads / buildings / traffic / gameplay /
  lighting), so the editor's World Partition conversion is a later,
  lossless step when the city grows beyond the district (Step 8+).
