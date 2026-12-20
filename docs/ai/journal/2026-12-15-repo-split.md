# Split the repository into engine and client

- **Date:** 2026-12-15
- **Agent:** local Qwen model (notes reviewed and corrected by Claude on 2026-12-20)

## Request
Split the single GITechDemo repository into an engine repository (Synesthesia3D and its tools) and a client repository (the demo application and its data).

## Changes
- **Engine repo:** the original repository, with the client's files deleted in a staged change. Its history was not rewritten, so older commits still contain the client.
- **Client repo:** a clone of `master`, rewritten with `git filter-repo --invert-paths` to drop the engine and tool paths (143 commits).
- The client reaches the engine through a directory junction, as a stand-in for a future git submodule.
- Output paths in the engine and tool projects became relative to `$(ProjectDir)` instead of `$(SolutionDir)`, so they do not depend on which solution builds them.

## Decisions
- `$(SolutionDir)` differs between the engine and client solutions, so anything shared by both must not use it.

## Verification
Built as Release x64 only. Debug, Profile and x86 were not built until 2026-12-20, when the split turned out to have broken the Debug client: the Visual Leak Detector runtime was no longer copied next to the executable (fixed in the reorganization).

## Corrections to the original notes
- "Engine paths removed from client history" holds only for the paths the engine had at the time of the split. Files under **older** engine paths are still in the client's history.

## Superseded
The junction was first `Code\Engine`; it is now `Code\Synesthesia3D`.

## Lessons
- Git Bash `sed -i` strips CRLF line endings here. Edit these files in binary mode or with an editor that keeps them.
