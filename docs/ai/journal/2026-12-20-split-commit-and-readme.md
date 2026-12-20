# Commit the split, audit the reorganization, new README

- **Date:** 2026-12-20
- **Agent:** Claude

## Request
Commit the repository split, list what is left to do before committing the reorganization, and draft a README for the engine.

## Changes
- Committed the split on its own in the engine and client repositories, from the checkpoint taken before the reorganization.
- Replaced `README.md`, which described the demo, with one for the engine.
- Recorded in `KNOWN_ISSUES.md` that the engine DLL imports `d3d12.dll`.
- Removed ignore rules for things neither repository layout has any more.
- Committed the reorganization and the documents in the engine repository. The client repository was left uncommitted on request.

## Verification
- Both repositories exported from their indexes into an empty folder and built: tools solution (Debug x86) and client (Release x64). The only warnings came from building under the temporary folder. The data compiled to the same number of models and textures.
- The freshly built client started, responded and exited with code 0. Its picture was not checked: the desktop session was locked.
- Nothing was read from the installed DirectX SDK while building the engine and tools (checked in the tracking logs).

## Open items
- `README.md` does not link to the demo's repository, which has no public address yet.
- The client's `README.md` and `appveyor.yml` still describe a single repository.
- The engine repository's remote is the original GITechDemo one; decide the repository names before pushing.
