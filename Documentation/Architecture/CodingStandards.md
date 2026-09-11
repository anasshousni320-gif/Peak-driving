# ApexDrive - Coding Standards

These rules apply to all code and assets in ApexDrive. They exist so the
project stays navigable and mergeable for years. Where Unreal's own coding
standard applies, it applies here too; this document adds project-specific
rules on top.

## 1. Naming conventions

### C++ identifiers

| Kind | Rule | Example |
|---|---|---|
| Project prefix | All project types are prefixed `AD` **after** the Unreal type prefix | `AADGameMode`, `UADGameInstance`, `FADVehicleData`, `EADVehicleType`, `IADSaveable` |
| UObject-derived classes | `U` | `UADGameInstance` |
| Actor-derived classes | `A` | `AADGameMode`, `AADPlayerController` |
| Structs | `F` | `FADVehicleData` |
| Enums | `E` (values: no prefix, `PascalCase`, explicit `_MAX` sentinel only where iterated) | `EADVehicleType::Sports` |
| Interfaces | `I` (class), `U` (meta) | `IADSaveable` / `UADSaveable` |
| Template/boilerplate classes | `T` | `TADArrayView` |
| Functions | `PascalCase`, verb-first | `ComputeBrakeForce` |
| Variables | `PascalCase`; booleans read as assertions | `bEngineRunning`, `WheelRadius` |
| Member variables | Same as variables, no `m_`/`_` prefixes | `CurrentGear` |
| Booleans | `b` prefix | `bSubstepping` |
| Constants / statics | `PascalCase` (Unreal style), not `SCREAMING_SNAKE` | `DefaultCellSizeMeters` |
| Logging category | `Log` prefix | `LogApexDrive` |
| Files | One class per pair, named exactly after the class without prefix letters as required by UHT for the primary class: `ADGameMode.h/.cpp` contains `AADGameMode` | `ADPlayerController.h` |

Note the last row: UnrealHeaderTool requires the file name to match the class
name for the primary generated class. Because `AADGameMode` is generated as
`ADGameMode`, the files are `ADGameMode.h/.cpp`. Keep this mapping: `UADX` →
`ADX.h`, `AADX` → `ADX.h`, `FADX` → free choice but stay consistent (`ADX.h`).

### Asset naming (Content)

Prefix every asset. No exceptions.

| Asset type | Prefix | Example |
|---|---|---|
| Blueprint class | `BP_` | `BP_SedanVehicle` |
| Data Asset (instance) | `DA_` | `DA_Vehicle_SportsCoupe` |
| Data Asset (subclass) | Defined in C++ as `UAD*DataAsset` | `UADVehicleDataAsset` |
| Material | `M_` | `M_AsphaltRoad` |
| Material Instance | `MI_` | `MI_AsphaltRoad_Wet` |
| Material Function | `MF_` | `MF_PuddleMask` |
| Static Mesh | `SM_` | `SM_RoadBarrier` |
| Skeletal Mesh | `SK_` | `SK_CoupeBody` |
| Particle System (Niagara) | `NS_` | `NS_TireSmoke` |
| Sound Wave / Cue | `SW_` / `SC_` | `SW_EngineIdle` |
| Texture | `T_` + suffix `_D`/`_N`/`_ORM`/`_M` | `T_CoupeBody_D`, `T_CoupeBody_N` |
| Widget Blueprint | `WBP_` | `WBP_HUD_Speedometer` |
| Level | `L_` | `L_TestTrack`, `L_MainMap` |
| Level Instance / P World | `LVI_` / `P_` | `LVI_CityBlock_A` |
| Input Mapping Context | `IMC_` | `IMC_OnFoot`, `IMC_Driving` |
| Input Action | `IA_` | `IA_Throttle` |
| Curve | `Curve_` | `Curve_EngineTorque` |
| Curve Table / Data Table | `CT_` / `DT_` | `DT_MissionRewards` |
| Blueprint Interface | `BPI_` | `BPI_Interactable` |
| Enum / Structure (Blueprint) | `E_` / `F_` | `E_Faction`, `F_MissionObjective` |

Folders in `Content/` are `PascalCase`, no spaces, and mirror `Source/`
system names (`Content/Vehicles`, `Content/Traffic`, ...).

## 2. File organization

- One primary class per `.h/.cpp` pair, files named after the class
  (see the UHT mapping above). Small related helper types may live in the same
  header; anything reused outside moves to its own pair.
- Header include order (with `IncludeOrderVersion.Unreal5_3` this is enforced
  by the build): matching header first, then module headers, then engine
  headers, then project headers.
- Includes are explicit: include what you use; no "everything" headers
  (`Engine.h` etc. are banned).
- System code lives in its system folder. If you cannot decide between two
  systems, the code is probably gameplay glue → `Source/ApexDrive/Gameplay/`.
- Editor-only code is wrapped in `#if WITH_EDITOR` / `#if WITH_EDITORONLY_DATA`
  and lives in `Source/ApexDrive/Tools/` when it is a tool.

## 3. Class responsibilities

- One class, one responsibility. A class named "Manager" that manages more than
  one thing is a design smell to refactor immediately.
- Game framework classes stay thin: `UADGameInstance` hosts subsystems,
  `AADGameMode` sets rules and defaults, `AADPlayerController` owns input and
  view. Business logic goes into systems, not into framework classes.
- No god classes, no utility dumps. If a "helper" file grows past a few
  functions, split it by domain.
- Systems expose data through Data Assets, behavior through interfaces and
  events (see ProjectArchitecture.md §4).

## 4. Blueprint naming and usage

- Every Blueprint asset uses the prefixes in §1. Blueprints subclass C++
  classes; they never duplicate C++ logic.
- Blueprints are for: configuration (subclass + exposed defaults), content
  wiring (widgets, level setup), and designer iteration on feedback/presentation.
- Blueprints are not for: anything in the per-frame simulation path, anything
  version-control-critical, anything a programmer would maintain.
- If a Blueprint grows past ~200 nodes or needs comments to explain flow,
  port it to C++.

## 5. Data asset naming

- Data Asset **classes** (C++): `UAD<Something>DataAsset` deriving from
  `UPrimaryDataAsset`, in the owning system's folder
  (e.g. `Source/ApexDrive/Vehicles/ADVehicleDataAsset.h` → `UADVehicleDataAsset`).
- Data Asset **instances**: `DA_<Domain>_<Name>` (e.g. `DA_Vehicle_SportsCoupe`,
  `DA_Traffic_HighwaySet`).
- Each asset class overrides `GetPrimaryAssetId()` to return a stable
  `PrimaryAssetType:Name` pair; asset names are stable identifiers and are never
  renamed casually once referenced.
- No gameplay code interprets asset names as logic. Name-based branching is a
  bug factory; add an enum/property to the asset instead.

## 6. Logging rules

- Use `LogApexDrive` for gameplay-relevant messages. System-specific categories
  (`LogADTraffic`, `LogADVehicles`, ...) may be added later per system, declared
  in the system's module header - never reuse engine categories for game logs.
- Verbosity discipline:
  - `Verbose` - spammy per-frame data. Never enabled by default.
  - `VeryVerbose` - dumping internals for deep debugging.
  - `Log` - state transitions (init, start, stop), one-shot events. Default.
  - `Warning` - recovered-but-suspicious conditions. Must be actionable.
  - `Error` - failed and not recovered. Must include what to do next.
  - `Fatal` - only for unrecoverable engine-level corruption. Practically never.
- No `UE_LOG` in tight per-frame loops without a verbosity gate.
- Messages are `TEXT()` literals or formatted with `%s`/`%d` + `*Ptr`/values.
  Never concatenate raw strings with `+`.
- User-facing text never goes through `UE_LOG`.

## 7. Commenting rules

- Every class gets a header comment block: what it is for, where it belongs,
  and the registration point if it is a framework class.
- Every file's first comment states its location path, so readers in a
  flattened view know where it lives.
- Public API members get `/** */` doc comments; comment **why**, not **what**,
  when the code is self-explanatory.
- `// TODO(Name):` marks planned work; `// NOTE:` marks non-obvious rationale.
  TODOs must be findable and have an owner.
- No commented-out code in committed files. Git remembers.
- No profanity, no jokes in identifiers; comments stay professional.

## 8. Error handling

- Validate at boundaries: `check()`/`ensure()` for programmer errors (things
  that indicate broken invariants), runtime guards for player/data errors.
- `check*` family: crashes are acceptable for broken invariants - fail loudly
  and early in Development builds.
- `ensure*` family: report once and continue - use when shipping builds should
  degrade instead of crash.
- Never `return` silently on invalid input in a public API; log a `Warning`
  with the reason and return a documented "invalid" result.
- Asset loading is asynchronous (`FStreamableManager`) and must handle missing
  assets gracefully - a bad data asset must never crash the game.
- Timers, delegates, and weak pointers are cleared on EndPlay; dangling
  delegate calls are bugs, not warnings.

## 9. Performance rules

- No allocations or string formatting in `Tick` paths. Cache and reuse.
- Prefer event-driven updates over polling; prefer timers with real intervals
  over `Tick` when the update rate is low.
- Data Assets are read-only at runtime: no per-frame writes into shared assets.
- Physics: Chaos substepping is on; never spawn/destroy physics bodies per
  frame; reuse pooled actors for traffic-scale objects.
- Streaming: respect World Partition (§8 of ProjectArchitecture); gameplay
  systems must degrade, not hard-fail, when the world region is unloaded.
- Debug drawing is gated behind `UADDeveloperSettings::bShowDebugOverlays` (or
  stricter per-system flags) so zero cost lands in shipping.
- Target frame budget on the reference PC (mid-range, from settings §1 of
  the architecture doc): 16.6 ms. Systems document their budget once they
  exist; profiling happens before optimization.

## 10. Source-control rules

- Generated folders are never committed: `Binaries/`, `Intermediate/`,
  `Saved/`, `DerivedDataCache/`, `Build/`, IDE files. `.gitignore` enforces this.
- Binaries (`Content/**` uassets, textures, meshes, audio) are tracked **only**
  via Git LFS; `.gitattributes` enforces it. Run `git lfs install` once per
  machine.
- Small, frequent commits with intent-revealing messages
  (`feat(vehicles): add engine torque curve consumption`). Never "update",
  never mixed-concern commits.
- The project compiles before every push. A red main branch blocks everyone -
  including future you.
- Branch model (solo/small team):
  - `main` - always compiling, always shippable. Protected by discipline.
  - `feature/<system>-<topic>` - short-lived; merged to `main` when compiling
    and validated. Delete after merge.
  - `exp/<topic>` - experiments that may break things; never merged wholesale.
  - No long-lived `develop` branch at this team size; `main` + short features
    is the practical default. Re-evaluate when more than ~4 developers.
- Content (.uasset) conflicts are avoided by splitting levels with World
  Partition/Data Layers and never having two people edit one asset. If a
  binary conflict happens, prefer one side wholesale; do not hand-merge LFS
  files.
- Third-party plugins require a written justification in the development log
  before landing, and live in `Plugins/<Name>` (never engine source edits).
