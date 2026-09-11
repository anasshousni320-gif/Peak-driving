# ApexDrive — Folder Structure Reference

> Authority: this document is the single source of truth for where files
> belong. If a file's home is unclear, resolve it here before creating it.

## Principles

1. **One feature = one folder.** A system's C++ code, its Content subfolder,
   and its documentation live under the same-named folder (`Vehicles/`,
   `Missions/`, ...). A feature never scatters files across other systems.
2. **C++ mirrors Content.** `Source/ApexDrive/<Feature>/` holds the code;
   `Content/<Feature>/` holds the assets it loads. When you add one, plan
   the other.
3. **Nothing crosses folders by hand.** If system A needs something from
   system B, it goes through an interface (`Content/Core/Interfaces`,
   `Source/ApexDrive/Core/`) or an event, never by `#include`ing the other
   feature's classes.

## Full tree with responsibilities

```
ApexDrive/
├── ApexDrive.uproject        Project descriptor: engine version, module, plugins.
├── .gitignore / .gitattributes   Source-control rules (see /E section of dev log).
├── README.md                 How to open, build, and run the project.
├── Config/                   Default*.ini settings committed to Git. Hand-editable.
│   ├── DefaultEngine.ini     Rendering, physics, maps, GameInstance/GameMode.
│   ├── DefaultGame.ini       Project metadata + UADDeveloperSettings values.
│   └── DefaultInput.ini      Enhanced Input class wiring.
│
├── Content/                  All .uasset/.umap (LFS-tracked).
│   ├── Core/
│   │   ├── Data/             UPrimaryDataAsset subclasses (FADVehicleData carriers,
│   │   │                     mission tables, tuning curves). One DA_ per entry.
│   │   ├── Interfaces/       Blueprint Interface assets (BPI_) shared across systems.
│   │   ├── Events/           Gameplay-event assets (GameplayTags, event payloads).
│   │   ├── Save/             SaveGame object defaults (US_ prefix).
│   │   └── Debug/            Debug-only widgets/actors excluded from shipping.
│   ├── Gameplay/             Shared gameplay actors/components not owned by one feature.
│   ├── Vehicles/             Step 2+: meshes, blueprints, data assets per vehicle.
│   ├── Traffic/              Step 3+: traffic patterns, lane data, spawn configs.
│   ├── Missions/             Step 4+: mission definitions, triggers, rewards.
│   ├── World/                Large-world pieces: landscapes, streamed tiles, landmarks.
│   ├── Presentation/         VFX (Niagara), audio, post-process materials.
│   ├── UI/                   UMG widgets (W_), HUD layouts, menu stacks.
│   ├── Maps/
│   │   └── TestTrack/        L_TestTrack — the first playable test map (World Partition).
│   └── Tests/                Automation-test assets and smoke-test maps.
│
├── Source/
│   ├── ApexDrive.Target.cs       Game target (Development/Test/Shipping).
│   ├── ApexDriveEditor.Target.cs Editor target.
│   └── ApexDrive/
│       ├── ApexDrive.h/.cpp  Module API, module class, LogApexDrive.
│       ├── ApexDrive.Build.cs  Module dependency list.
│       ├── Core/             Foundation classes (ADGameInstance, ADGameMode,
│       │                     ADPlayerController, ADDeveloperSettings). Shared,
│       │                     feature-agnostic code lives here.
│       ├── Gameplay/         Cross-feature gameplay components/utilities.
│       ├── Vehicles/         Step 2: AADVehicle (Chaos pawn), input + telemetry
│       │                     components, ADVehicleTypes.h, data asset.
│       ├── Traffic/          Step 3: traffic manager, lane following.
│       ├── Missions/         Step 4: mission manager, objective graph.
│       ├── World/            World Partition helpers, streaming customization.
│       ├── Presentation/     Camera, post-process, audio hooks driven by gameplay.
│       ├── UI/               C++ widget bases exposing data; layout stays in BP.
│       ├── Tests/            Automation tests (ApexDriveVehicleTests.cpp).
│       └── Tools/            Editor-only utilities (kept out of runtime targets).
│
├── Plugins/                  Project-local plugins only. Third-party plugins are
│                             optional and must be listed in README with a license.
│
├── Documentation/
│   ├── Architecture/         ProjectArchitecture.md, CodingStandards.md,
│   │                         FolderStructure.md.
│   ├── GameDesign/           Design pillars, progression, economy (design-owned).
│   ├── VehicleHandling/      Handling model docs, tuning reference (Step 2).
│   ├── MissionDesign/        Mission grammar, objective templates (Step 4).
│   └── DevelopmentLog/       DevelopmentLog.md — dated entries, decisions, follow-ups.
│
└── Tests/                    Out-of-engine test plans/checklists (see
                              Documentation validation checklist).
```

## Rules for adding files

| Kind of file | Where it goes |
|---|---|
| New C++ class owned by feature X | `Source/ApexDrive/<X>/AD<Name>.h/.cpp` |
| New C++ class shared by 2+ features | `Source/ApexDrive/Core/` (then document why) |
| New Blueprint subclass of C++ class X | `Content/<X>/BP_<Purpose>.uasset` |
| Tunable data (stats, curves, tables) | Data Asset in `Content/Core/Data/`, never hardcoded |
| Cross-system contract | Blueprint Interface in `Content/Core/Interfaces/` or C++ interface in `Source/ApexDrive/Core/` |
| Debug helper | `Content/Core/Debug/` or `Source/ApexDrive/Tools/`, gated by `UADDeveloperSettings::bShowDebugOverlays` |
| Editor-only utility | `Source/ApexDrive/Tools/` (never referenced by runtime classes) |

## Naming quick reference

| Asset type | Prefix | Example |
|---|---|---|
| Blueprint (actor) | `BP_` | `BP_SportsCar` |
| Data Asset | `DA_` | `DA_Vehicle_SportsCar` |
| Blueprint Interface | `BPI_` | `BPI_Damageable` |
| Widget | `W_` | `W_HUD_Main` |
| Map | `L_` | `L_TestTrack` |
| SaveGame class | `US_` | `US_PlayerProgress` |
| Enum (C++) | `EAD` | `EADVehicleType` |
| Struct (C++) | `FAD` | `FADVehicleData` |

The full standard lives in `Documentation/Architecture/CodingStandards.md`.
