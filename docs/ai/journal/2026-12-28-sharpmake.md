# Generate the projects with Sharpmake

- **Date:** 2026-12-28
- **Agent:** Claude

## Request

Replace the handwritten Visual Studio projects of all three repositories with [Sharpmake](https://github.com/ubisoft/Sharpmake) scripts, and drop 32-bit, Python 2.7, Visual Leak Detector and Visual Studio 2022.

## Changes

- `*.sharpmake.cs` scripts replace all solutions, projects, `.props` and `.targets` files. Each repository has a script for its own solution, and includes those of the layers below.
- `generate.bat` downloads a pinned Sharpmake and writes the solution. `setup.bat` prepares a new clone.
- Assets and shaders are ordinary build steps that run in parallel. The Python scripts are gone.
- Debug builds list leaked memory with a small class in Synesthesia3D.
- 64-bit only. File and folder names no longer contain the platform.

## Decisions

- **Sharpmake** because it is C#, covers the other platforms GITechDemo might be ported to, and the owner of the repository knows it.
- **Only Visual Studio 2026**, with its own compiler. A second version would double the builds for something that nobody here can test. To add one, extend `Target.All` in Synesthesia3D's `Common.sharpmake.cs`, and add `[target.DevEnv]` to the names of the solutions, projects and object folders. The new compiler needed minutes for the macro `S3DHASH`, which is a function now.
- **An application builds everything into its own `build` folder.** The submodules stay untouched, and two applications cannot get in each other's way.
- **The asset tools are always built in Release**, so the assets are compiled once for all configurations. This takes a second project for Synesthesia3D's DLL, because a solution cannot build two configurations of the same project. The tools do without whole program optimization, which made every build after an edit in Synesthesia3D take 11 seconds instead of 2.
- **The build steps depend on a few sources of the tools**, not on the tools themselves. Those are new after every change in Synesthesia3D, which would compile all assets again.
- **The compiler and linker options are the old ones**, compared one by one. Sharpmake only spells out more defaults.

## Verification

- All configurations build without warnings, and all programs start and close normally.
- The compiled assets are identical to those of the old build, and so are the pictures.
- Editing a shader, a shader include, a texture, a material, a tool or a source file rebuilds exactly what it should, in MSBuild and in Visual Studio's own check.
- A mistake in a shader or an asset fails the build with the file's name. Four deliberate memory leaks were all listed.

## Open items

- Release packages: the script that made them is gone, and a workflow on GitHub is to replace it.
