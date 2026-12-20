# Flatten the engine repository

- **Date:** 2026-12-16
- **Agent:** local Qwen model (notes reviewed and corrected by Claude on 2026-12-20)

## Request
Remove the leftover nesting in the engine repository and give consumers a clean way to use the engine.

## Changes
- The contents of `Synesthesia3D/` and `Solutions/` moved to the repository root; project, solution and include paths updated.
- Added `Synesthesia3D.props`: the engine, not the client, now states which include directories are public, and copies its DLL next to the consuming application.
- The junction was renamed to `Code\Synesthesia3D`, which restored the client's original relative paths.

## Decisions
- Outputs no longer include `$(SolutionName)`, which had put the engine DLL in a different folder depending on the solution that built it.

## Verification
Release x64 only, for the tools solution and the client solution. See [the split](2026-12-15-repo-split.md) for what that missed.

## Superseded
- The engine root was on the public include path. The public surface is now `include/` and GMTL only.
- Output folders `Bin/` and `BinTemp/` are now `build/msvc/bin` and `build/msvc/obj`.

## Lessons
- Moving a project up a level silently changes where `$(ProjectDir)..\` points: one build wrote outside the repository before this was caught. After moving projects, check where the outputs actually landed.
