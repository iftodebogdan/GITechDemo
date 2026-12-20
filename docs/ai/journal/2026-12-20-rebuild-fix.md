# Fix command line rebuild of the tools solution

- **Date:** 2026-12-20
- **Agent:** Claude

## Request
`msbuild -t:Rebuild -m` on `Synesthesia3DTools.sln` failed with `LNK1181`. Find out whether it can be fixed.

## Changes
In both tool projects, the `CustomBuildStep` run after `Clean` (it deleted the copied DLLs) is now a plain target, `DeleteCopiedDependencies`.

## Decisions
The cause, from a diagnostic log: a `CustomBuildStep` run after `Clean` also runs `PrepareForBuild`, which sets `BuildProjectReferences` to false. In a rebuild that happens before references are resolved, so the tools only asked the engine project for its output path and linked without waiting for it.

The engine project has the same kind of step in Debug. It was left alone: with no project references, it cannot cause this.

## Verification
- `-t:Rebuild -m` on the tools solution: Debug, Profile and Release, x86 and x64, twice each, no warnings or errors.
- `-t:Clean` still removes the copied DLLs, and a following build restores them (Release x64).
- `-t:Rebuild -m` on the client solution: Debug and Release x64 passed.
- Not tried: rebuilding from the Visual Studio IDE.

## Open items
None.
