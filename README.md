# stg: vertical shoot-'em-up (Unreal Engine 5.8, C++)

A vertical STG with a top-down orthographic camera. Game rules are in
[`spec/GAME_SPEC.md`](spec/GAME_SPEC.md); balance numbers are in `spec/data/*.csv`.
Project rules for contributors (and Claude Code) are in [`CLAUDE.md`](CLAUDE.md).

## Requirements

### Required
| Tool | Version | Notes |
|---|---|---|
| Windows | 10 or 11, 64-bit | Only Win64 is built and tested. |
| Unreal Engine | **5.8** (tested on 5.8.4) | `EngineAssociation` in `stg.uproject` is `5.8`. Install through the Epic Games Launcher or build from source. |
| Visual Studio | **Community 2026** (or Professional/Enterprise) | See the components below. |
| MSVC toolset | **14.50** (tested 14.50.35717) | UBT picks the newest installed 14.50 toolset. |
| Windows SDK | **10.0.22621** | Windows 11 SDK. |
| Git + Git LFS | Git LFS 3.x | `.uasset`, `.umap`, `.fbx`, `.blend`, images and audio are stored in LFS. |

#### Visual Studio components
The repo includes a [`.vsconfig`](.vsconfig). Open the Visual Studio Installer, choose
**More > Import configuration**, and pick that file. It installs:

- Workloads: **Game development with C++**, **Desktop development with C++**,
  **.NET desktop development**
- Individual components: MSVC v14.50 x64/x86 build tools, C++ ATL for v14.50,
  C++ Clang tools, Windows 11 SDK (10.0.22621), .NET Framework 4.6.2 targeting pack,
  Unreal Engine debugger and IDE integration

The project also opens in JetBrains Rider; the MSVC toolset and SDK above are still needed.

### Optional (art, audio and tooling)
| Tool | Version | Used for |
|---|---|---|
| Blender | 5.3 | Headless asset builds: `art/blender/build_<id>.py` |
| Python | 3.10+ | `tools/*.py`: needs `numpy`, `scipy`, `Pillow`, `PyYAML`, `scikit-image` |

Unreal's bundled Python runs `tools/import_to_unreal.py` and the other editor scripts;
the `PythonScriptPlugin` and `EditorScriptingUtilities` plugins are enabled in `stg.uproject`.

## Getting started

```powershell
git lfs install
git clone <repo-url> stg
cd stg
git lfs pull
```

1. Right-click `stg.uproject` and choose **Generate Visual Studio project files**
   (the `.sln` files are not committed).
2. Build the editor target, either from Visual Studio (`stgEditor`, *Development Editor*, *Win64*)
   or from PowerShell:

   ```powershell
   & "<UE_ROOT>\Engine\Build\BatchFiles\Build.bat" stgEditor Win64 Development "<repo>\stg.uproject" -WaitMutex
   ```

   Close the editor first: UBT will not build while Live Coding is active.
3. Open `stg.uproject`.

## Automation tests

```powershell
& "<UE_ROOT>\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "<repo>\stg.uproject" `
  -ExecCmds="Automation RunTests Stg.; Quit" -unattended -nullrhi -nosplash -nosound -stdout
```

Keep the trailing dot in `Stg.`. Without it the filter also matches engine tests.

## Repo layout
- `spec/`: game rules and CSV data tables (source of truth for numbers)
- `Source/stg/`: C++ gameplay module
- `Content/`: Unreal assets (Git LFS)
- `art/`: references, `manifest.yaml`, Blender build scripts. `art/export/` is generated and not committed.
- `audio/export/`: generated WAVs (`python tools/gen_audio.py`)
- `tools/`: generators, validators, Unreal import and scenario scripts
