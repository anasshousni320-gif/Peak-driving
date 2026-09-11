# ApexDrive

Open-world driving game built on **Unreal Engine 5.3**, C++-first, PC (Windows) target.
Blueprints are used for configuration, layout, and designer workflows only.

## Requirements

- Unreal Engine 5.3.x installed via Epic Games Launcher (C++ workload: Visual Studio 2022 with "Game development with C++" and Windows 10/11 SDK)
- Git + Git LFS (`git lfs install` once per machine)
- Engine plugins used: Enhanced Input + Chaos Vehicles (both enabled in `ApexDrive.uproject`; nothing to install)

## Opening the project

1. Double-click `ApexDrive.uproject` (first open compiles the C++ and takes a while), or right-click it → **Generate Visual Studio project files** and build from `ApexDrive.sln` with the **Development Editor** configuration (F5).
2. The editor opens the default startup map. The TestTrack map is created in Step 2; until then `EditorStartupMap`/`GameDefaultMap` stay commented out in `Config/DefaultEngine.ini`.

## Repository layout (summary)

```
Config/          Engine + game settings (Default*.ini)
Content/         .uasset/.umap assets (Git LFS)
Source/          C++ (ApexDrive module; feature folders under Source/ApexDrive/)
Plugins/         Project-local plugins only; third-party = optional, license in README
Documentation/   Architecture docs, standards, development log
Tests/           Out-of-engine test plans and checklists
```

Full details: `Documentation/Architecture/FolderStructure.md`

## Building from the command line

```bat
:: Editor (day-to-day)
"C:\Program Files\Epic Games\UE_5.3\Engine\Build\BatchFiles\Build.bat" ApexDriveEditor Win64 Development -project="%CD%\ApexDrive.uproject"

:: Game (validates a shipping-like target compiles)
"C:\Program Files\Epic Games\UE_5.3\Engine\Build\BatchFiles\Build.bat" ApexDrive Win64 Development -project="%CD%\ApexDrive.uproject"
```

## Source control

- `.gitignore` excludes all generated files (Binaries/Intermediate/Saved/DDC); `Build/` is tracked (project icon).
- `.gitattributes` routes binaries through **Git LFS**. Run `git lfs install` before your first `git add`.
- Branching: `main` stays shippable; work happens on `feature/<step>-<name>` branches merged when the step's validation checklist passes.

## Optional third-party plugins

None installed. If one is ever added, it must be listed here with its license and why it's needed.
