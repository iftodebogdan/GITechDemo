# Reorganize the engine folders

- **Date:** 2026-12-16 to 2026-12-20
- **Agent:** local Qwen model (first stage), then Claude

## Request
Take over from a local Qwen model that was going in circles: check its work, then plan and carry out the folder reorganization it had attempted.

## Changes
- New layout: `include/`, `src/`, `external/`, `tools/`, `docs/`, with all build output under `build/`. The current map is in [ARCHITECTURE.md](../../ARCHITECTURE.md), section 3.
- Public headers moved to `include/Synesthesia3D/` and are included as `<Synesthesia3D/...>`; the client was updated to match.
- Added `Export.h`; exported `HalfFloat`; made `ColorUtility.h` public; removed the unused `Mutex.h`.
- The Debug build copies the Visual Leak Detector runtime next to consuming applications again.
- `.gitattributes` in both repositories updated for the new vendored paths.

## Decisions
- A conventional `include/` + `src/` layout, so that a later CMake and Linux port maps onto it directly. Visual Studio projects stay at the root until then. The old `port/linux` branch is ignored.
- Vendored code lives in folders named `external/`.
- Checkpoints are git stashes, not commits.

## First stage: flattening
On 2026-12-16 Qwen removed the nesting left over from [the split](2026-12-15-repo-split.md):

- The contents of `Synesthesia3D/` and `Solutions/` moved to the repository root.
- `Synesthesia3D.props` was added, so that the engine, not the client, states which include directories are public and copies its DLL next to the consuming application.
- The junction was renamed to `Code\Synesthesia3D`, which restored the client's original relative paths.
- Outputs stopped including `$(SolutionName)`, which had put the engine DLL in a different folder depending on the solution that built it.

It was only built as Release x64. The public include path (then the engine root) and the output folders (`Bin/`, `BinTemp/`) have since changed again.

## Review of the earlier work
Qwen had moved no files for the reorganization, and its analysis was wrong or incomplete where it mattered:

- `Debug.h` was not safe to drop from the public side casually: it supplied `S3D_DBGPRINT` to four engine files and was the only source of `assert` for most client translation units in Release.
- `ColorUtility.h` is used outside the engine, by `TextureCompiler`.
- `<lz4/...>` resolved through the project's `IncludePath`, not its include directories.
- The client's `GITechDemo.vcxitems` holds 404 paths to the `fxc.exe` vendored in the engine, which any move of that folder must update.

## Verification
- Engine and client, Debug, Profile and Release, x86 and x64: 12 of 12 builds with no warnings or errors, before and after.
- DLL exports (Release x64): the only additions are two `HalfFloat` members.
- The client's Release and Debug x64 builds started and rendered correctly.

## Open items
- `msbuild -t:Rebuild -m` on `Synesthesia3DTools.sln` fails with `LNK1181`. It did so before the reorganization too. (Fixed later the same day.)
- Older engine paths remain in the client's history; decide whether to filter them before its first push.
- Replace the junction with a git submodule, and update the client's `appveyor.yml` to match.
- The engine's `README.md` still describes the demo application. (Rewritten later the same day.)

## Lessons
- Moving a project up a level silently changes where `$(ProjectDir)..\` points: one build wrote outside the repository before this was caught. After moving projects, check where the outputs landed.
- A baseline build of every configuration before moving anything is what exposed the breakage left by the split.
- Renaming vendored folders means updating `.gitattributes` too. This was missed at first and pointed out by the user.
