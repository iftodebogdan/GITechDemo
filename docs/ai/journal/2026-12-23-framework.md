# Reorganize the client and extract the framework

- **Date:** 2026-12-20 to 2026-12-23
- **Agent:** Claude

## Request

Once the engine had its own repository, give the client a clean layout and separate what any application needs from what is specific to GITechDemo, so that a second application does not have to start as a fork. The framework should later become a repository of its own.

## Changes

- New folder layout. The engine is a submodule of the framework.
- `framework/` is a static library with the window, main loop, loading, display modes, render resources, render passes, artist parameters and three modules: ImGui, profiler and free camera.
- GITechDemo keeps its render passes, pipeline, shaders, assets and the content of its user interface.
- HelloShader, a sample with its own solution, uses only the framework.
- Shaders are built by shared rules, which replaced a block of commands per shader and configuration.

## Decisions

- **The framework has no pipeline and no render passes.** Each application writes its own.
- **Modules instead of base classes.** The first version had an `ImGuiApp` base class. It worked, but every optional feature would have needed its own class in the hierarchy, and an application could not mix them. Modules are members that register themselves, which makes the order visible in the class.
- **The renderer is not a module.** Every application has one, and the engine has a null renderer for those that draw nothing. A separate `RenderApp` class was folded into `App` for this reason.
- **No wrappers around external libraries.** A wrapper around gainput was built and rejected: each feature of the library, such as controllers, would have to be added to it again.
- **A `CreateApp()` function instead of a macro or a client-owned `main`.** The application is created after all global objects, and forgetting the function gives a clear linker error. It depends on the framework being a static library.
- **One library for all modules.** The linker already leaves out what an application does not use.
- **C++14.** Shader constants are shared between source files through a class template with a function-local static, not C++17 inline variables.
- **Every project builds into a `build` folder next to itself**, so the framework works the same from any location.

## Lessons

- Global objects in a static library have no guaranteed construction order relative to the application's. Every list that they register in became a function-local static.
- Visual Studio's up-to-date check ignores custom targets unless they write `.tlog` files. MSBuild alone does not have this check, so building from the command line does not reveal the problem.
- The compiler's warning about member order does not catch modules declared in the wrong order. The assert in `Module` does.

## Verification

- All six configurations of both solutions, with warnings as errors.
- Compiled shader listings compared with those from before the work.
- Frames of a build with animation, film grain and random seeds disabled, compared pixel by pixel before and after each step.
- Startup, exit and leak reports in Debug, compared with the previous version.
- Fullscreen, resolution and refresh rate, alt-tab, moving focus between the user interface and the camera, and the clipboard shortcuts in parameter fields: checked in Debug and Release (x64) by a script that sends real mouse and keyboard input.

## Open items

- Decide whether the parameter windows and the texture viewer should become a framework module.
- Let a client supply a header that turns framework features on or off, like ImGui's `imconfig.h`.
- Move `framework/` to its own repository. It will need its own licence file, `.gitignore`, `Directory.Build.props`, and the `Framework.rc` line of `.gitattributes`.
