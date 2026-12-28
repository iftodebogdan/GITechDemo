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

GITechDemo renders the Sponza scene, and optionally a set of material test spheres, with a deferred, physically based pipeline on Direct3D 9. It serves as a testbed for rendering techniques and for Synesthesia3D.

```text
GITechDemo       render passes, pipeline, shaders, assets, user interface content     this document
framework/       window, main loop, loading, resources, pass tree, modules            framework/docs/ARCHITECTURE.md
Synesthesia3D    thin abstraction over Direct3D 9                                     framework/external/Synesthesia3D/docs/ARCHITECTURE.md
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
assets/                   source models and textures, and the scripts that compile them
scripts/                  release builds and asset builds
framework/                SynesthesiaFramework (git submodule), which contains Synesthesia3D as its own submodule
docs/                     this document, known issues, AI work journal
.github/workflows/        builds every pull request on GitHub, and merges it
build/                    generated, ignored by git
```

At the root: `GITechDemo.sln`, `GITechDemo_win.vcxproj` (settings and Windows files), `GITechDemo.vcxitems` (file list), `Directory.Build.props` (64-bit build tools for every project).

## 4. Application class and frame

`GITechDemo` (`src/GITechDemo.h`) derives from the framework's `App` and has three modules: the framework's `ImGuiModule` and `ProfilerModule`, and its own `GITDCameraModule`.

| Function | Does |
|---|---|
| constructor | sets the framework's `StartupSettings`: the title, and turns on the loading console, keeping the display awake, and the build information in the title |
| `OnInit()` | registers the render target callback (section 7), gives the profiler the root pass |
| `OnLoadResources()` | `RenderScheme::AllocateResources()` |
| `OnUpdate()` | animates the light, then computes the matrices and depth constants used by most shaders |
| `OnDraw()` | `RenderScheme::Draw()` |
| `OnRelease()` | `RenderScheme::ReleaseResources()` |

`GITDCameraModule` derives from the framework's `FlyCameraModule`. It sets the starting position, ignores the user's input while the user interface has the focus, and flies through the scene by itself after a period without input (`RenderConfig::Camera::AnimationTimeout`).

- The camera and light animations follow Perlin noise. Because of them, two runs never produce the same frame. Comparing images needs both turned off, as well as film grain, fog movement and the random seed of the Poisson points.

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
| - Scene Geometry | `SceneGeometryPass` | the scene |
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
- **Every vertex shader ends with `PatchVSOutputPositionForHalfPixelOffset()`**, which corrects Direct3D 9's half-pixel offset. It needs the size of the current render target, which `OnChangeActiveRenderTarget()` in `GITechDemo.cpp` keeps up to date in `UtilsParams`.
- Some constants are shared by passes that need different values, such as `DownsampleParams` and `LumaAdaptParams`. Each pass sets all the ones it depends on before drawing.

## 8. User interface

`UIPass` contains the main menu, a window for each category of artist parameters, the texture viewer and the quit dialog. The profiler's windows come from the framework.

- `UIPass::Update()` builds the user interface and `UIPass::Draw()` draws it. A changed parameter therefore takes effect in the next frame.
- The parameter windows are generated from the list of artist parameters. **Parameter names must be unique**, because ImGui confuses controls with equal labels. Debug builds check this at startup.
- While the user interface does not have the input, the menu fades out and the windows become translucent.

## 9. Build

Visual Studio 2022 or later, toolset v143. Clone with `--recursive`.

```text
MSBuild.exe GITechDemo.sln -m -p:Configuration=<Debug|Profile|Release> -p:Platform=<Windows_x64|Windows_x86>
```

| | Debug | Profile | Release |
|---|---|---|---|
| optimized | no | yes | yes |
| GPU and CPU timings, profile markers | yes | yes | no |
| lists leaked memory at exit | yes | no | no |
| pauses drawing when not in focus | no | no | yes |

Building the project also:

1. compiles the shaders to check them, and copies them to the run folder (`SynesthesiaFramework.targets`);
2. in a post-build step, builds Synesthesia3D's asset tools in Release for the same platform, then compiles the assets that need it.

| Output | Path |
|---|---|
| binaries | `build/msvc/bin/<x86 or x64>/<Configuration>/` |
| run folder: compiled assets and shaders | `build/run/` |
| logs of the scripts and asset tools | `build/logs/` |
| release packages | `build/package/` |

- The run folder is the working directory. The project sets it for the debugger; anything else that starts the executable has to do the same.
- GitHub builds all configurations of every pull request, but skips step 2, so a problem with the assets does not show there.
- Do not build two configurations at once: their post-build steps write the same files.
- The framework, Synesthesia3D and the libraries build into `build` folders of their own, next to their projects.
- `scripts/build_all.bat` builds Release and Profile for both platforms and puts them, with the assets, in `build/package/`.

## 10. Assets

`assets/` holds the sources. `scripts/build_data.py` runs three scripts there, which call Synesthesia3D's `ModelCompiler` and `TextureCompiler` and write to `build/run/`:

| Script | Compiles |
|---|---|
| `compile_sponza_model.py` | the scene and its textures |
| `compile_pbr_materials.py` | the test sphere and its materials |
| `compile_utility_textures.py` | sky, noise, lens flare and other textures |

- A file is compiled if its output is missing, or if it or the asset compiler is newer than the script. Each script updates **its own modification time** when it finishes, to remember when it last ran.
- To force everything, pass `rebuild` to `build_data.py`.
- The scripts ignore the exit codes of the asset tools, so an error only shows in the build output and in `build/logs/`, or when the application starts, which then lists the missing files and exits.
- The scripts use the Python 2.7 in `framework/tools/`.
- `noise_volume_texture.py` is not part of the build. It generates `textures/noise.dds`, the density map of the fog, and needs a full Python installation: the one in `framework/tools/` lacks the `random` module.

## 11. How to make common changes

Source files have no licence header.

### Add a render pass

1. Create the class in `src/render/`, with `IMPLEMENT_RENDER_PASS` and the four functions it declares. `BloomPass` is a good model.
2. Add both files to `GITechDemo.vcxitems` **and** its `.filters`.
3. Include it and add it with `ADD_RENDER_PASS` in `RenderScheme.cpp`, at the point in the frame where it should run.
4. Draw child passes, if any, with `DrawSubpasses()`.

### Add a shader

1. Create the `.hlsl` file in `shaders/`, starting from a similar one. Give its constants names that no other shader uses.
2. Add it to `GITechDemo.vcxitems` as an `AppShader` item, and to its `.filters`.
3. Include it in `Shaders.h`.
4. Add `SYN_DECLARE_SHADER` to `AppResources.h` and `SYN_DEFINE_SHADER` to `AppResources.cpp`.

### Add a render target or texture

Declare it in `AppResources.h` and create it in `AppResources.cpp`. A texture's source goes into the matching `textures` folder in `assets/`, where the script for that folder finds it; its compression settings are in that script. Models are listed in the scripts by name.

### Add a setting

1. Add a static variable to `RenderConfig` in `AppResources.h` and define it in `AppResources.cpp`. A shader constant needs neither.
2. Add an artist parameter for it in `AppResources.cpp`, with a unique name. It appears in the user interface by itself.
