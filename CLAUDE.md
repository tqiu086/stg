# Vertical STG: project rules for Claude Code

Windows, Unreal Engine 5.8, C++, Blender. Replace `Stg` below with the real project and module name.

## What this project is
Vertical shoot-'em-up with a top-down orthographic camera. Read `spec/GAME_SPEC.md` first. All balance numbers live in `spec/data/*.csv`. **Never hard-code a number that is in a CSV.** If a number must change, edit the CSV and update the spec note.

## Units and axes (do not deviate)
- 1 spec-meter = 100 Unreal units. 1 Blender unit = 1 m. Blender scene unit scale = 1.0, units in meters.
- Play plane is Unreal Z = 0. **+X = up the screen, +Y = right.** Ships face +X.
- Blender convention: ship nose points +Y, top faces +Z, origin at the ship's center (the core). The FBX axis settings live in `art/blender/lib/common.py`. They are set once by exporting `art/blender/axis_test.py` (an arrow) and checking it points along +X in Unreal. Do not guess; re-run that test if anything changes.
- The player's blinking core is the only damageable point. Its position is the mesh origin and a socket named `SOCKET_Core`.

## Repo map
- `spec/` game rules and data tables (source of truth for numbers)
- `art/refs/` the user's 2D drafts. `art/manifest.yaml` lists every asset. `art/blender/` build scripts. `art/export/` FBX output (generated, do not hand-edit)
- `audio/export/` generated WAVs (`tools/gen_audio.py`; replace a file with your own of the same name and re-import)
- `tools/` generators, validators, Unreal import script
- `Source/Stg/` C++ gameplay. `Content/` Unreal assets

## Gameplay code rules
- C++ for logic; Blueprints only for tuning and visuals. Do not edit Blueprint graphs.
- Load CSVs as DataTables (row structs in C++). Boss-defeat scaling is a pure function of the defeat counter.
- Bullets are **not Actors**. Use a `BulletManager` (instanced static meshes plus circle or capsule collision math). Expect up to about 1000 live bullets late in a run.
- Pure rule functions (XP, trophy multiplier, level stats, bomb cooldown, scaling) get automation tests using numbers from the spec.
- Damage rule: only the core takes damage. Hull vs enemy hull only blocks.

## Art pipeline rules
- Every asset has an entry in `art/manifest.yaml` (size in meters, tier, tri budget, sockets). Scripts read the manifest; do not hard-code sizes.
- One script per asset: `art/blender/build_<id>.py`, run headless: `blender.exe --background --python art/blender/build_<id>.py -- --out art/export`
- Tier 1: simple extruded or beveled hull plus the user's concept art as the top-down base color (emissive for glows). Tier 2: hand-modeled hard surface, only when time allows.
- After building: render top and 3/4 previews, compare with the reference, iterate at most 3 rounds, then show the user. Run `tools/validate_asset.py` (dimensions, origin, applied scale, naming, tris) before export.
- Muzzles are empties named `SOCKET_Muzzle_01...`; they import as sockets.
- Naming: `SM_` static mesh, `T_` texture, `M_` material, `MI_` instance, `DT_` data table, `BP_` blueprint, `SW_` sound wave.
- Export FBX with fixed axes and scale; import with `tools/import_to_unreal.py` through `-ExecutePythonScript`, or through an Unreal MCP when the editor is open.

## Commands (checked on this machine 2026-11-18)
Engine is UE 5.8.4 at `D:\UE_5.8` (not Program Files). Project file is `stg.uproject`, module `stg`, editor target `stgEditor`. Visual Studio Community 2026 at `D:\vs\1`; UBT picks MSVC 14.50.35717 and Windows SDK 10.0.22621. Run UE commands from PowerShell: Git Bash `cmd //c` mangles the quoted paths.
- Blender (5.3.0), verified headless: `& "D:\blender\blender.exe" --background --python <script> -- <args>`
- Build (verified, full Development Editor build succeeds in about 46 s): `& "D:\UE_5.8\Engine\Build\BatchFiles\Build.bat" stgEditor Win64 Development "D:\unreal projects\Stg\stg\stg.uproject" -WaitMutex`. Close the editor first; UBT refuses to build while Live Coding is active (or press Ctrl+Alt+F11 in the editor).
- Run editor script (verified 2026-11-18, editor closed). The script path must be absolute; a relative one resolves against the engine's Binaries folder: `& "D:\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "D:\unreal projects\Stg\stg\stg.uproject" -ExecutePythonScript="D:/unreal projects/Stg/stg/tools/setup_background.py" -unattended -stdout`
- Scenarios (verified; build first, editor closed): `powershell -File tools/run_scenario.ps1 -Scenario BG` (A-G, BG, MOUSE, PERF, SHOW, CAM, BAL, SND; add `-Extra "-StgNoBackground"` for a frame-cost baseline, or `-Extra "-StgCamProjection=0 -StgCamPitch=-80"` to try a camera without editing the CSV; `-Extra "-StgDebugBorders"` draws the battlefield, move-limit and seating-zone lines, which are off by default). Screenshots go to `Saved/StgShots/`.
- Automation tests (verified; build first, editor closed): `& "D:\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "D:\unreal projects\Stg\stg\stg.uproject" -ExecCmds="Automation RunTests Stg.; Quit" -unattended -nullrhi -nosplash -nosound -stdout -FullStdOutLogOutput`. Keep the trailing dot in `Stg.`: plain `Stg` also matches engine tests such as `ConstGet`. Results are the `LogAutomationController` lines in stdout; the last line is `TEST COMPLETE. EXIT CODE: 0`.
- Audio (verified 2026-12-05): `python tools/gen_audio.py` (about 12 s; writes `audio/export/SW_*.wav`), then import with the editor script command above using `-ExecutePythonScript="D:/unreal projects/Stg/stg/tools/import_to_unreal.py --audio"`. Scenarios run with `-nosound -benchmark` (both turn audio off), so SND checks the counted plays, not the speakers.
- Regenerate player table, verified (Python at `D:\conda\python`, prints total XP 57300): `python tools/gen_player_levels.py`

## Working agreements
- Order of work: setup, one ship end to end, greybox game with placeholders, art batch, polish, optional background. Gameplay never waits for art.
- Things Claude Code should not attempt alone: Niagara effects, UMG layout, judging visual quality. Ask the user to do or review those.
- Before a big step, state the plan in two or three lines. After a step, show the screenshot or test result that proves it works.
- Open assumptions are listed at the bottom of `spec/GAME_SPEC.md` (A1-A16). Raise one when it blocks a decision; do not silently change it.
