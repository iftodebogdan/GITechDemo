# GITechDemo architecture

The application's structure, contracts and pitfalls, so that a change can start here and not with a read of every source file.

## Contents

1. [How to read and maintain this document](#1-how-to-read-and-maintain-this-document)
2. [Overview](#2-overview)
3. [Layout](#3-layout)
4. [Application class and frame](#4-application-class-and-frame)
5. [Resources and settings](#5-resources-and-settings)
6. [Render pipeline](#6-render-pipeline)
7. [Shaders](#7-shaders)
8. [User interface](#8-user-interface)
9. [Build](#9-build)
10. [Assets](#10-assets)
11. [How to make common changes](#11-how-to-make-common-changes)

## 1. How to read and maintain this document

- Read sections 2 and 3, then only the sections your task touches. Open sources for the details of what you are changing.
- **The code is the authority.** Where this document disagrees with it, fix the document in the same change.
- **Update it in the same change** when files, structure, build settings or behaviour change. Known defects belong in [KNOWN_ISSUES.md](KNOWN_ISSUES.md), not here.
- Cite files and symbol names, never line numbers.
- State only what the code shows. Label anything unverified.

## 2. Overview

GITechDemo renders the Sponza scene, and optionally a set of material test spheres, with a deferred, physically based pipeline on Direct3D 12, Direct3D 11, Vulkan or Direct3D 9. It serves as a testbed for rendering techniques and for Synesthesia3D.

```text
GITechDemo       render passes, pipeline, shaders, assets, user interface content     this document
framework/       window, main loop, loading, resources, pass tree, modules            framework/docs/ARCHITECTURE.md
Synesthesia3D    thin abstraction over the graphics APIs                              framework/graphics/docs/ARCHITECTURE.md
```

This document covers only the first layer. Startup, the main loop, how resources load, how shader constants become C++ variables and how render passes run are in the [framework's document](https://github.com/iftodebogdan/SynesthesiaFramework/blob/main/docs/ARCHITECTURE.md).

GITechDemo's code is in the namespace `GITechDemoApp`. `src/FrameworkTypes.h` brings the framework's resource and pass classes into it, where they take precedence over Synesthesia3D's classes of the same name.

## 3. Layout

```text
src/                      application class, precompiled header
src/modules/              GITDCameraModule
src/render/               RenderScheme (the pipeline) and every render pass
src/resources/            render resources, settings, artist parameters, PBRMaterial
src/platform/windows/     resource script, icon
shaders/                  the application's shaders
assets/                   source models and textures
framework/                SynesthesiaFramework (git submodule), which contains Synesthesia3D as its own submodule
tests/                    the render test, with its reference images
docs/                     this document, known issues, AI work journal
.github/workflows/        builds and tests every pull request on GitHub, and merges it
build/                    generated, ignored by git
```

At the root: `GITechDemo.sharpmake.cs` (describes the projects and the assets), `generate.bat` (writes `GITechDemo.sln`), `setup.bat` (for a new clone).

## 4. Application class and frame

`GITechDemo` (`src/GITechDemo.h`) derives from the framework's `App` and has three modules: the framework's `ImGuiModule` and `ProfilerModule`, and its own `GITDCameraModule`.

| Function | Does |
|---|---|
| constructor | passes its `StartupSettings` to the framework's `App`: the title, and turns on the loading console, keeping the display awake, and the build information in the title |
| `OnInit()` | gives the profiler the root pass, and turns film grain and anisotropic filtering off if the application has to be deterministic. Handles `-light-direction` |
| `OnLoadResources()` | `RenderScheme::AllocateResources()` |
| `OnUpdate()` | animates the light, then computes the matrices and depth constants used by most shaders |
| `OnDraw()` | `RenderScheme::Draw()` |
| `OnRelease()` | `RenderScheme::ReleaseResources()` |

`GITDCameraModule` derives from the framework's `FlyCameraModule`. It sets the starting position, ignores the user's input while the user interface has the focus, and flies through the scene by itself after a period without input (`RenderConfig::Camera::AnimationTimeout`).

GITechDemo has one command line option of its own, `-light-direction <x> <y> <z>`: the direction in which the sun shines, which then does not move. With [the framework's options](https://github.com/iftodebogdan/SynesthesiaFramework/blob/main/docs/ARCHITECTURE.md#command-line-options) for the camera, it does not fly through the scene by itself.

- The camera and light animations follow Perlin noise. Because of them, two runs do not produce the same frames. To compare images, use the framework's options `-deterministic`, `-unattended` and `-screenshot`. The first one also turns off film grain and anisotropic filtering, which graphics drivers do differently, and the second one the user interface.

## 5. Resources and settings

| File | Holds |
|---|---|
| `src/resources/AppResources.h` | declarations of every shader, model, texture and render target; the `RenderConfig` structure |
| `src/resources/AppResources.cpp` | the objects themselves, and all artist parameters with their default values |
| `src/resources/Shaders.h` | includes every shader, which puts its constants in `GITechDemoApp::HLSL` |
| `src/resources/PBRMaterial.h` | `PBRMaterial`: albedo, normal, roughness and metallic textures of a test sphere. A resource type of the application's own |

- `RenderConfig` holds the settings that are not shader constants. Its `Window` and `Camera` parts are the framework's own settings.
- **Defaults come from the artist parameters**, whose constructors write them. A setting without a parameter has to be initialized where it is defined.
- Shaders are listed in roughly descending order of compile time, because loading starts in that order.
- Pairs of buffers that a pass alternates between are arrays of pointers, such as `BloomBuffer[2]`.
- `FullScreenTri` is a triangle that covers the screen, used by every full screen effect. `PostProcessingPass` creates it.

## 6. Render pipeline

`src/render/RenderScheme.cpp` creates every pass. The order there is the order in which they run:

| Pass | Class | Does |
|---|---|---|
| Shadow Map for Directional Light | `ShadowMapDirectionalLightPass` | cascaded shadow maps |
| Reflective Shadow Map for Directional Light | `RSMDirectionalLightPass` | the light's view of the scene, for indirect light |
| **G-Buffer** | `GBufferPass` | |
| - Scene Geometry | `SceneGeometryPass` | the scene. Blended materials (`AM_BLEND`) are not supported yet: no pass draws them, and they cast no shadows |
| - PBR Material Test Spheres | `PBRMaterialTestPass` | the test spheres |
| - Depth Downsample | `DepthDownsamplePass` | linear and hyperbolic depth, at full and quarter resolution |
| **Lighting** | `LightingPass` | |
| - Resolve Depth Buffer | `ResolveDepthBufferPass` | copies the G-Buffer's depth to the light accumulation buffer |
| - Directional Light | `DirectionalLightPass` | direct light and shadows |
| - Screen Space Reflection | `ScreenSpaceReflectionPass` | |
| - SSAO | `SSAOPass` | before indirect and volumetric light, so as not to darken them |
| - Indirect Light | `DirectionalIndirectLightPass` | one bounce, from the reflective shadow map |
| - Sky | `SkyPass` | after SSAO, to avoid halos, and after reflections, to keep the sky out of them |
| - HDR Downsample for Bloom | `HDRDownsampleForBloomPass` | before volumetric light, so that it does not bloom |
| - Directional Light Volume | `DirectionalLightVolumePass` | volumetric light |
| **Post-Processing** | `PostProcessingPass` | |
| - HDR Downsample | `HDRDownsamplePass` | quarter and sixteenth size copies, for tone mapping and others |
| - Depth of Field | `DepthOfFieldPass` | also vignette, chromatic aberration and lens distortion |
| - Motion Blur | `MotionBlurPass` | |
| - Bloom | `BloomPass` | |
| - Lens Flare | `LensFlarePass` | |
| - HDR Tone Mapping | `HDRToneMappingPass` | also film grain and the adaptation to brightness |
| - FXAA | `FXAAPass` | |
| - ASCII Effect | `ASCIIPass` | off by default |
| Copy to back buffer | `CopyToBackBufferPass` | |
| UI | `UIPass` | section 8 |

A pass that is turned off returns early from `Draw()`, and later passes have to work without its output.

**Render states are not reset between passes.** A pass that changes one saves the old value and restores it.

## 7. Shaders

The framework's document explains the format. What is specific to GITechDemo:

- `Utils.hlsli` is included by most shaders. It holds the constants of the frame (`FrameParams`: matrices), shared constants (`UtilsParams`) and helpers such as normal encoding, early depth rejection and alpha testing. `BRDFUtils.hlsli`, `CSMUtils.hlsli`, `PostProcessingUtils.hlsli` and `RSMCommon.hlsli` hold helpers for their areas.
- **Shaders don't have to care about Direct3D 9's half-pixel offset.** Synesthesia3D corrects it, because the framework's `StartupSettings::D3D9HalfPixelCorrection` is on by default.
- Some constants are shared by passes that need different values, such as `DownsampleParams` and `LumaAdaptParams`. Each pass sets all the ones it depends on before drawing.

## 8. User interface

`UIPass` contains the main menu, a window for each category of artist parameters, the texture viewer and the quit dialog. The profiler's windows come from the framework.

- `UIPass::Update()` builds the user interface and `UIPass::Draw()` draws it. A changed parameter therefore takes effect in the next frame.
- The parameter windows are generated from the list of artist parameters. **Parameter names must be unique**, because ImGui confuses controls with equal labels. Debug builds check this at startup.
- While the user interface does not have the input, the menu fades out and the windows become translucent.

## 9. Build

```text
setup.bat       once, after cloning: submodules and git options, then generate.bat
generate.bat    after adding, moving or deleting files
MSBuild.exe GITechDemo.sln -m -p:Configuration=<Debug|Profile|Release>
```

`generate.bat` writes `GITechDemo.sln` with Sharpmake, from `GITechDemo.sharpmake.cs` and the scripts of the framework and of Synesthesia3D, which it includes. How they work is explained in [Synesthesia3D's document](https://github.com/iftodebogdan/Synesthesia3D/blob/main/docs/ARCHITECTURE.md#4-build), and the shader rules in the [framework's](https://github.com/iftodebogdan/SynesthesiaFramework/blob/main/docs/ARCHITECTURE.md#11-build).

| | Debug | Profile | Release |
|---|---|---|---|
| optimized | no | yes | yes |
| GPU and CPU timings, profile markers | yes | yes | no |
| lists leaked memory at exit | yes | no | no |
| pauses drawing when not in focus | no | no | yes |

Everything generated is in `build/`, except the solution:

| Output | Path |
|---|---|
| binaries | `build/bin/<configuration>/` |
| the asset tools | `build/tools/` |
| external libraries from vcpkg | `build/libraries/` |
| run folder: compiled assets and shaders | `build/run/` |
| logs of the asset tools | `build/logs/` |

- The run folder is the working directory. The project sets it for the debugger; anything else that starts the executable has to do the same.
- GitHub builds all configurations of every pull request. Only Release includes the `assets` folder, for the render test. Without the folder, the project for the assets is left out.
- Do not build two configurations at once: they write the same run folder.

### Render test

After a Release build, double-click one of these in `tests/`. Both take about a minute:

| Script | Does |
|---|---|
| `render_test.bat` | renders an image on every graphics API, in software rendering mode and on the graphics card, and compares it with its reference. If one differs, it names the images to look at |
| `update_references.bat` | replaces the references, after a change that is meant to look different. Look at them before committing them |

The [framework's document](https://github.com/iftodebogdan/SynesthesiaFramework/blob/main/docs/ARCHITECTURE.md#render-test) explains which images are compared. GitHub runs the part in software rendering mode for every pull request. The summary page of the run shows the results. If the test fails, it also links to an image with the differences, which GitHub deletes after 7 days. A comment on the pull request then links to both.

- `tests/references/` has the reference images. Its subfolder `local/`, which git ignores, has the one of your graphics card.
- The camera and the sun, set in `render_test.bat`, were chosen so that every effect that is on by default shows: turning one off gives a difference of 0.1 or more, with a limit of 0.02. The exception is motion blur, because the camera does not move.

## 10. Assets

`assets/` holds the sources. The project `GITechDemo_Assets` compiles them into `build/run/` with Synesthesia3D's `ModelCompiler` and `TextureCompiler`, each file in a build step of its own. `GITechDemo` depends on it, so starting the application from Visual Studio compiles what has changed. The assets and the tools are always built in Release, whatever configuration `GITechDemo` has, so the assets are compiled once for all of them.

`GITechDemoAssets` in `GITechDemo.sharpmake.cs` lists the files:

- the two models, by name;
- every texture in their `textures` folders. Metallic and roughness maps become `L8`, all others `A8R8G8B8`;
- the textures in `assets/textures`, by name, each with its format and number of mip levels.

Sponza's materials are in `assets/models/sponza/sponza.mtl`. The demo uses `map_Kd` (color), `norm` (normals), `map_Pm` and `map_Pr` (metalness and roughness). `Pm` and `Pr` are multiplied with those, or used alone if there is no texture. `map_d` turns on the alpha test, which reads the alpha channel of the color texture.

An error in an asset fails the build and shows in Visual Studio's error list. The logs in `build/logs/` have the details.

`noise_volume_texture.py` is not part of the build. It generates `textures/noise.dds`, the density map of the fog, and needs Python.

## 11. How to make common changes

Source files have no licence header.

### Add a render pass

1. Create the class in `src/render/`, with `IMPLEMENT_RENDER_PASS` and the four functions it declares. `BloomPass` is a good model.
2. Run `generate.bat`.
3. Include it and add it with `ADD_RENDER_PASS` in `RenderScheme.cpp`, at the point in the frame where it should run.
4. Draw child passes, if any, with `DrawSubpasses()`.

### Add a shader

1. Create the `.hlsl` file in `shaders/`, starting from a similar one. Give its constants names that no other shader uses.
2. Run `generate.bat`.
3. Include it in `Shaders.h`.
4. Add `SYN_DECLARE_SHADER` to `AppResources.h` and `SYN_DEFINE_SHADER` to `AppResources.cpp`.

### Add a render target or texture

Declare it in `AppResources.h` and create it in `AppResources.cpp`. A texture's source goes into the matching `textures` folder in `assets/`. The textures of the models are found there when `generate.bat` runs. Any other texture, and every model, needs a line in `GITechDemoAssets`, in `GITechDemo.sharpmake.cs`.

### Add a setting

1. Add a static variable to `RenderConfig` in `AppResources.h` and define it in `AppResources.cpp`. A shader constant needs neither.
2. Add an artist parameter for it in `AppResources.cpp`, with a unique name. It appears in the user interface by itself.
