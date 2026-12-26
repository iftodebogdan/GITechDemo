# Synesthesia3D architecture

The engine's structure, contracts and pitfalls, so that a change can start here and not with a read of every source file.

## Contents

1. [How to read and maintain this document](#1-how-to-read-and-maintain-this-document)
2. [Overview](#2-overview)
3. [Layout and header boundary](#3-layout-and-header-boundary)
4. [Build](#4-build)
5. [Object model](#5-object-model)
6. [Resources](#6-resources)
7. [Lifecycle](#7-lifecycle)
8. [Backends](#8-backends)
9. [Threading model](#9-threading-model)
10. [Serialization](#10-serialization)
11. [Utilities](#11-utilities)
12. [Tools](#12-tools)
13. [How to make common changes](#13-how-to-make-common-changes)
14. [Portability and known issues](#14-portability-and-known-issues)

## 1. How to read and maintain this document

- Read sections 2 and 3, then only the sections your task touches. Open sources for the details of what you are changing.
- **The code is the authority.** Where this document disagrees with it, fix the document in the same change.
- **Update it in the same change** when files, structure, public API, build settings, file formats or behaviour change. Known defects belong in [KNOWN_ISSUES.md](KNOWN_ISSUES.md), not here.
- Cite files and symbol names, never line numbers.
- State only what the code shows. Label anything unverified.

## 2. Overview

Synesthesia3D is a small C++ rendering engine, built as a Windows DLL on **Direct3D 9 with Shader Model 3.0**. It is licensed under the GPL, version 3 or later.

It provides a thin abstraction over the graphics API:

- resource creation and lifetime (buffers, textures, render targets, shaders), addressed by typed handles;
- shader constant management;
- render and sampler state with redundant-change filtering;
- device loss and resolution changes;
- profiler markers with GPU timing;
- binary texture and model formats, with offline converters.

It does **not** provide a scene graph, camera, material system, window or input handling, or any rendering technique. Those belong to the application.

Its consumer is **GITechDemo**, a global illumination demo in a separate repository (the "client repo"). The client includes this repository as a git submodule at `framework/external/Synesthesia3D`, references `Synesthesia3D_win.vcxproj` as a project dependency and imports `Synesthesia3D.props`. A public API change usually needs a matching client change.

A minimal use:

```cpp
Renderer::CreateInstance(API_D3D9);
Renderer* renderer = Renderer::GetInstance();
renderer->Initialize(hWnd);
ResourceManager* resources = renderer->GetResourceManager();
```

## 3. Layout and header boundary

```text
include/Synesthesia3D/        public API
include/Synesthesia3D/utils/  public utility headers
src/core/                     API-independent implementation
src/backends/d3d9/            Direct3D 9 and 9On12
src/backends/null/            NULL backend
src/utils/                    utility implementations and private helpers
src/                          DLL entry point, precompiled header
external/                     vendored: d3d9, d3d9on12, gmtl, lz4, vld
tools/                        ModelCompiler, TextureCompiler, common code
tools/external/               vendored: assimp, devil
docs/                         this document, AI journal, Doxygen config and logo
appveyor.yml                  CI: builds the tools solution, Debug and Release, x86 and x64
build/                        generated, ignored by git
```

At the root: `Synesthesia3D_win.vcxproj` (engine DLL), `Synesthesia3D.vcxitems` (file list), `Synesthesia3D.props` (for consumers), `Synesthesia3DTools.sln`, `Synesthesia3D.licenseheader`.

### The boundary

- Consumers get `include/` and `external/gmtl/include` only (`S3DPublicIncludeDirs` in `Synesthesia3D.props`), and write `#include <Synesthesia3D/Renderer.h>`.
- A public header may include only other public headers, GMTL and the standard library. `src/` headers are private.
- Exported symbols carry `SYNESTHESIA3D_DLL` (`Export.h`): `dllexport` while the engine builds (`SYNESTHESIA3D_EXPORTS`), `dllimport` for consumers.
- STL types cross the DLL boundary, so the engine and its consumers must be built with the same toolset, configuration and runtime.
- Public headers write GMTL names in full (`gmtl::Vec4f`) and contain no using-directives. Engine and tool sources get `using namespace gmtl;` from their precompiled headers.

### Public headers

| Header | Declares | Implemented in |
|---|---|---|
| `Renderer.h` | `Renderer`, `DeviceCaps` | `src/core/Renderer.cpp` |
| `ResourceManager.h` | `ResourceManager` | `src/core/ResourceManager.cpp` |
| `Handle.h` | `Handle<T>` | - |
| `ResourceData.h` | enums (`API`, `PixelFormat`, `BufferUsage`, ...), `s3d*` types, `VertexElement`, `ShaderInputDesc`, `Model`, file format constants | `src/core/ResourceSerialization.cpp` |
| `Buffer.h` | `Buffer` | `src/core/Buffer.cpp` |
| `VertexFormat.h` | `VertexFormat` | `src/core/VertexFormat.cpp` |
| `VertexBuffer.h`, `VertexBuffer.inl` | `VertexBuffer` | `src/core/VertexBuffer.cpp` |
| `IndexBuffer.h` | `IndexBuffer` | `src/core/IndexBuffer.cpp` |
| `Texture.h` | `Texture` | `src/core/Texture.cpp` |
| `RenderTarget.h` | `RenderTarget` | `src/core/RenderTarget.cpp` |
| `ShaderProgram.h` | `ShaderProgram` | `src/core/ShaderProgram.cpp` |
| `ShaderInput.h`, `ShaderInput.inl` | `ShaderInput` | `src/core/ShaderInput.cpp` |
| `RenderState.h` | `RenderState` | `src/core/RenderState.cpp` |
| `SamplerState.h` | `SamplerState` | `src/core/SamplerState.cpp` |
| `Profiler.h` | `Profiler`, profiler macros | `src/core/Profiler.cpp` |
| `Export.h` | `SYNESTHESIA3D_DLL` | - |

Public utilities are in section 11.

### Backend files

In `src/backends/d3d9/`, each of `Renderer`, `ResourceManager`, `RenderState`, `SamplerState`, `Profiler`, `ShaderProgram`, `Texture`, `RenderTarget`, `VertexBuffer`, `IndexBuffer` and `VertexFormat` has a `<Name>D3D9.h` / `.cpp` pair. In addition:

- `MappingsD3D9.h` / `.cpp`: tables from engine enums to D3D9 values;
- `RendererD3D9On12.h` / `.cpp`.

`src/backends/null/` has the same set as `<Name>NULL.h` / `.cpp`, without mappings.

## 4. Build

Visual Studio 2022 or later, toolset v143. There is no CMake build yet.

| File | Role |
|---|---|
| `Synesthesia3D.vcxitems` (+`.filters`) | the list of engine source and header files; no settings |
| `Synesthesia3D_win.vcxproj` (+`.filters`) | DLL settings; imports the `.vcxitems` |
| `Synesthesia3D.props` | imported by consumers |
| `tools/*_win.vcxproj` | the two tools |
| `Synesthesia3DTools.sln` | engine and tools |

`Synesthesia3DTools.sln` has `Debug` and `Release`, on `Windows_x86` and `Windows_x64` (`Win32` and `x64` in the projects). The engine project also has `Profile`, which only consuming solutions build (the client repo does); from this repository, build `Synesthesia3D_win.vcxproj` directly to get it.

```text
MSBuild.exe Synesthesia3DTools.sln -m -p:Configuration=Release -p:Platform=Windows_x64
```

**Do not hook a `CustomBuildStep` to `Clean` in a project that has project references.** It also runs `PrepareForBuild`, which sets `BuildProjectReferences` to false, so a command line `-t:Rebuild` links before the referenced project is built (`LNK1181`). The tool projects therefore delete their copied DLLs in a plain target, `DeleteCopiedDependencies`. The engine project still has such a step in Debug, which is harmless only because it has no project references.

| Output | Path |
|---|---|
| binaries | `build/msvc/bin/<x86 or x64>/<Configuration>/` |
| intermediates | `build/msvc/obj/<project>/<x86 or x64>/<Configuration>/` |
| engine DLL | `Synesthesia3D_<x86 or x64>_<Configuration>.dll` |

### Settings

| | Debug | Profile | Release |
|---|---|---|---|
| defines | `_DEBUG`, `D3D_DEBUG_INFO` | `_PROFILE`, `NDEBUG` | `NDEBUG` |
| optimisation | off | on, whole program | on, whole program |
| extra libraries | `vld.lib`, `dxerr.lib` | - | - |
| profile markers | yes | yes | no |

All configurations define `SYNESTHESIA3D_EXPORTS`, use warning level 3 with **warnings as errors**, and link `d3d9.lib` and `d3dx9.lib`.

Include directories: `include`, `src`, `external/d3d9/include`, `external/d3d9on12/include`, `external/gmtl/include` (and `external/vld/include` in Debug). `external/` is also on `IncludePath`, which is how `<lz4/lz4hc.h>` resolves.

Every `.cpp` uses the precompiled header `src/stdafx.h` except `src/dllmain.cpp`.

### Vendored libraries

| Directory | Use |
|---|---|
| `external/d3d9` | DirectX SDK headers and libraries (D3DX, DxErr), and `fxc.exe` under `bin/`, which the client's build calls by path to compile its shaders at build time, into assembly listings (the engine compiles them again at run time): moving this folder means updating the client |
| `external/d3d9on12` | 9On12 headers |
| `external/gmtl` | header-only math library; part of the public API |
| `external/lz4` | compiled into the engine DLL **as C++**, with `stdafx.h` added to the `.c` files; exported from the DLL, which is where the tools get `LZ4_compress_HC` |
| `external/vld` | Visual Leak Detector, Debug only |
| `tools/external/assimp`, `tools/external/devil` | tools only |

At run time, applications also need the DirectX End-User Runtime (June 2010) for D3DX.

### Consuming the engine

`Synesthesia3D.props` defines `S3DPublicIncludeDirs` and a target, `CopySynesthesia3DRuntime`, that copies the engine DLL (and in Debug the Visual Leak Detector files) next to an application's output. A consumer imports the props file, adds `$(S3DPublicIncludeDirs)` to its include directories and adds a project reference.

### Preprocessor switches

| Macro | Set in | Effect |
|---|---|---|
| `SYNESTHESIA3D_EXPORTS` | engine project | export instead of import |
| `ENABLE_D3D9_ON_12` | `ResourceData.h`, default 1 | compiles the 9On12 backend and adds `API_D3D9On12` |
| `ENABLE_PROFILE_MARKERS` | `Profiler.h`, from `_DEBUG` / `_PROFILE` | profiler macros |

### API documentation

`docs/Synesthesia3D.doxyfile` configures Doxygen; its output (`docs/html/`) is ignored by git.

## 5. Object model

### Renderer singleton

`Renderer` (`include/Synesthesia3D/Renderer.h`, `src/core/Renderer.cpp`) is the root object. There is at most one.

- `Renderer::CreateInstance(API)` creates `RendererD3D9`, `RendererD3D9On12` or `RendererNULL`. A second call asserts and does nothing.
- `Renderer::Initialize(hWnd)` (backend) creates the device and the managers below.
- `Renderer::GetInstance()`, `GetAPI()` and `GetAPIName()` are static.
- `Renderer::DestroyInstance()` calls `ResourceManager::ReleaseAll()` while the instance pointer is still set, then clears the pointer and deletes the renderer. Keep that order: releasing resources reaches back into `Renderer::GetInstance()`.

The renderer owns one of each:

| Accessor | Class | Role |
|---|---|---|
| `GetResourceManager()` | `ResourceManager` | creates, finds and destroys resources |
| `GetRenderStateManager()` | `RenderState` | blend, depth, stencil, cull, fill, scissor, sRGB write |
| `GetSamplerStateManager()` | `SamplerState` | state of the 16 sampler slots |
| `GetProfiler()` | `Profiler` | markers and GPU timing |

`GetDeviceCaps()` returns the `DeviceCaps` filled in by the backend.

### Core classes and backend subclasses

Each class with API-specific behaviour is an abstract (or partly abstract) class in `include/Synesthesia3D/`, with shared logic in `src/core/` and one subclass per backend in `src/backends/`. Constructors and destructors are protected: only `ResourceManager` (for resources) and `Renderer` (for managers) create them. Client code holds handles and raw pointers, and never deletes these objects itself.

A backend override normally calls the base method, which does the API-independent bookkeeping (render target stack, active shader input, lock state, device state).

### Handles

`ResourceManager` keeps one `ResourcePool` per resource type: vertex formats, index buffers, vertex buffers, shader inputs, shader programs, textures, render targets, models.

- `Create*` returns a `Handle<T>`, such as `Handle<Texture>`. It is a 32-bit value: the slot in the pool (low 16 bits) and that slot's generation (high 16 bits). Handles of different types do not convert into each other.
- A default constructed handle (value 0) means failure or "none", which can also be written as `NullHandle`. Test it with `if (handle)`. This does not tell whether the resource still exists; `Get*` does.
- `Release*` deletes the object and raises the slot's generation before the slot is reused, so the old handles are stale: they never refer to another resource. It also sets the handle it is given to `NullHandle`, unless that is const or a temporary; other copies become stale. It ignores an empty handle, and asserts on a stale one, because that means a double release.
- `Get*` returns `nullptr` for an empty or stale handle, without an assert.
- `Get*Count()` is the number of existing resources. Resources cannot be enumerated by counting up handles.
- A pool has at most 65,536 slots, and a slot is retired after 65,535 uses. `Create*` asserts and returns an empty handle when the pool is full.
- `FindTexture()` and `FindModel()` look up by the path the resource was loaded from; with `strict = false` a substring match is tried after the exact one.

### Ownership rules that are easy to get wrong

- Every resource has **one owner, which releases it**; there is no reference counting. Everything else keeps the handle and calls `Get*` when it needs the object. Only the owner may also keep the pointer, because it dangles after the release.
- A `Model` owns its meshes' vertex format, index buffer and vertex buffer: `ReleaseModel()` releases them through `Model::Mesh::~Mesh()`.
- A `Model` does **not** own or load textures. `Model::TextureDesc` only stores a file path; the application loads the texture itself. (The `ReleaseModel()` doc comment says textures are destroyed too; the code does not do that.)
- A `RenderTarget` creates its color and depth textures as ordinary `ResourceManager` textures, but `ReleaseRenderTarget()` does **not** release them. They live until `ReleaseTexture()` or `ReleaseAll()`. Never release one while its render target still exists: the target keeps raw pointers to it.
- A `ShaderInput` refers to its `ShaderProgram`; release the input first. A `VertexBuffer` refers to its `VertexFormat` and `IndexBuffer`.
- `ReleaseAll()` unbinds everything, then deletes models, vertex formats, index buffers, vertex buffers, shader inputs, shader programs, render targets and textures, in that order. All handles are stale afterwards, and new resources can be created.

## 6. Resources

### Buffer: the CPU shadow copy

`Buffer` is the base of `IndexBuffer`, `VertexBuffer`, `Texture` and `ShaderInput`. It owns a block of system memory (`GetData()`), zero-filled on creation. The client only ever edits this shadow copy; `Update()` copies it into the GPU resource.

The update flow is `Lock(mode)`, write into the shadow copy, `Update()`, `Unlock()`. `Bind()` creates the GPU resource and `Unbind()` destroys it (used at creation and around a device reset); `Enable()` and `Disable()` attach it to the pipeline.

Render targets and depth textures (`BU_RENDERTAGET`, spelled that way in `BufferUsage`, and `BU_DEPTHSTENCIL`) get no shadow copy until `Texture::GetMipData()` is first called.

### Vertex format, vertex buffer, index buffer

- `VertexFormat` is an array of up to 16 `VertexElement` (offset, `VertexAttributeType`, `VertexAttributeSemantic`, semantic index) plus a stride. `Initialize()` takes variadic (semantic, type, index) triples and packs them tightly; `SetAttribute()` sets one, after which you call `SetStride(CalculateStride())`. `Update()` rebuilds the API declaration.
- `VertexBuffer` is bound to one `VertexFormat` and optionally one `IndexBuffer`. Enabling it also binds both.
- `VertexBuffer::Position<T>()`, `Normal<T>()`, `TexCoord<T>()` and the other accessors (`VertexBuffer.inl`) return a reference into the shadow copy. If the attribute is missing they silently use offset 0, so check `Has*()` first.
- `IndexBuffer` holds 16-bit (`IBF_INDEX16`) or 32-bit (`IBF_INDEX32`) indices.
- `Renderer::DrawVertexBuffer()` draws one buffer; a buffer without an index buffer is drawn non-indexed.

### Textures

`Texture` covers 1D, 2D, 3D and cube textures (`TextureType`) in the `PixelFormat` list.

- All mip levels (and all six faces of a cube) are in one allocation. Cube data is face-major: `face index * GetCubeFaceOffset() + GetMipOffset(mip)`. Use `GetMipData(face, mip)` for cubes and `GetMipData(mip)` for the rest; `GetData()` and `GetElementCount()` assert on a `Texture`.
- `mipCount = 0` means a full chain. `R32F`-family and depth formats are not mipmapable.
- Compressed formats (DXT1/3/5) are limited to 2D and cube. Dimensions are rounded up to a multiple of 4, and `GetBytesPerPixel()` returns the size of a 4x4 block.
- `ValidatePixelFormat()` replaces a format the device does not support with the closest supported one, so the created format can differ from the requested one.
- **Sampler settings live on the texture** (filter, addressing, anisotropy, LOD bias, border color, sRGB). They are copied into the `SamplerState` manager every time a shader input that references the texture is committed.
- `GenerateMips()` runs on the CPU through `ColorUtility` and is slow.
- `BU_NONE` construction is deferred: it only happens when loading from file.

### Render targets

`RenderTarget` wraps up to four color textures (MRT) and an optional depth texture.

- Sizes are either fixed, or ratios of the back buffer. Ratio-based ("dynamic") targets are recomputed when rebound, for example after a resolution change.
- `targetCount = 0` (depth only) creates one `PF_NONE` color target (the D3D9 `NULL` FourCC), because D3D9 cannot bind a depth buffer alone.
- `Enable()` pushes onto a static stack and `Disable()` pops and re-enables the previous target; with an empty stack the back buffer is current. Pair them strictly, and disable only the active target (`GetActiveRenderTarget()`).
- `CopyColorBuffer()` reads a color buffer back into a 2D texture of the same size and format.

### Shader programs and shader inputs

`ShaderProgram` is a compiled vertex or pixel shader with its constant table (`std::vector<ShaderInputDesc>`). `ShaderInput` is a `Buffer` holding the values for those constants; several inputs can exist for one program.

Usage:

1. `CreateShaderProgram(path, type, entry)` compiles the file and builds the table.
2. `CreateShaderInput(program)` allocates the values buffer.
3. Look up each constant once with `GetInputHandleByName()` or `GetInputHandleByNameHash(S3DHASH("name"))`. The returned handle is an index into the table.
4. `SetFloat4()`, `SetMatrix4x4()`, `SetTexture()`, `SetStruct()` and so on write into the buffer only.
5. `program->Enable(input)` uploads every constant and binds every sampler's texture; then draw; then `program->Disable()`.

Rules:

- Values changed after `Enable()` are not uploaded until `CommitShaderInput(input)`. The no-argument `CommitShaderInput()` asserts in Debug builds (see [KNOWN_ISSUES.md](KNOWN_ISSUES.md)).
- A sampler constant stores a `Handle<Texture>` (`s3dSampler`). An unset one is empty, and so is one whose texture was released: `Enable()` then binds no texture for it.
- `Enable()` asserts if the program is already enabled.
- Constants are packed in table order at `ShaderInputDesc::nOffsetInBytes`. Array elements are spaced 16 bytes apart (one `float4` register).
- Matrices are uploaded one column per register (GMTL is column-major, matching HLSL's default packing).
- In `_DEBUG` builds a failed name lookup is printed to `std::cout`; it returns `false` in all builds (constants optimised away by the compiler are absent from the table).

### Render and sampler state

`RenderState` and `SamplerState` are deferred: setters only record values. The backend's `Flush()` sends them to the API, and `Renderer::DrawVertexBuffer()` flushes both just before drawing. Each has `Reset()` to restore defaults and flush.

`RenderState::Reset()` defaults: no blending (`ONE`/`ZERO`), no alpha test, cull CCW, depth test on with `CMP_LESSEQUAL` and depth writes on, all color channels written, no depth bias, no stencil, solid fill, no scissor, no sRGB write.

`SamplerState` defaults: point filtering without mips, wrap addressing, anisotropy 1, no sRGB.

### Profiler

`Profiler` provides nested markers, optionally with GPU timing, through `PUSH_PROFILE_MARKER`, `PUSH_PROFILE_MARKER_WITH_GPU_QUERY` and `POP_PROFILE_MARKER`.

- `ENABLE_PROFILE_MARKERS` is 1 in `_DEBUG` and `_PROFILE` builds and 0 otherwise; the macros then expand to nothing.
- Pushes and pops must balance (the destructor asserts).
- GPU results arrive frames later. `RetrieveGPUProfileMarkerResult(label)` returns a negative value until one is ready. Only the newest ready result per label is kept, so labels of timed markers should be unique within a frame.

## 7. Lifecycle

### Startup

1. `Renderer::CreateInstance(api)`.
2. `Renderer::Initialize(hWnd)`. The client calls it on the thread that owns the window. `RendererD3D9::Initialize()` then:
   - creates the `IDirect3D9` driver (`CreateDriver()`);
   - builds present parameters: windowed, `D3DSWAPEFFECT_DISCARD`, `A2R10G10B10` back buffer preferred, `D24S8` auto depth-stencil, no VSync;
   - reads the device caps and picks the lowest supported resolution;
   - creates the device with hardware vertex processing and `D3DCREATE_MULTITHREADED` (plus `FPU_PRESERVE` on x86), falling back to software vertex processing;
   - creates the resource manager, render state, sampler state and profiler;
   - sets the state `DS_READY`.
3. `SetDisplayResolution(size, offset, fullscreen, refreshRate, vsync)` with the real window size. The client does this from its update loop.
4. Load resources (`ResourceManager::Create*`).

### Frame

The device state (`DeviceState`, `Renderer::GetDeviceState()`) drives the loop. The client's `GITechDemo::Draw()` is the reference:

```cpp
if (renderer->GetDeviceState() == DS_PRESENTING)
    renderer->SwapBuffers();        // presents the PREVIOUS frame

if (renderer->BeginFrame())         // false while the device is lost
{
    // Clear, Enable render targets and shaders, DrawVertexBuffer, Disable
    renderer->EndFrame();
}
```

| Call | State before | State after |
|---|---|---|
| `BeginFrame()` | `DS_READY` | `DS_RENDERING` |
| `EndFrame()` | `DS_RENDERING` | `DS_PRESENTING` |
| `SwapBuffers()` | `DS_PRESENTING` | `DS_READY` |

`BeginFrame()` asserts if `SwapBuffers()` was skipped. Presenting at the start of the next frame gives the GPU more time to finish. `BeginFrame()` and `EndFrame()` also bracket the profiler's disjoint timestamp query.

### Drawing

`DrawVertexBuffer(vb, vtxOffset, primCount, vtxCount, idxOffset)`:

1. flushes sampler states, then render states;
2. enables the vertex buffer (and with it its format and index buffer);
3. draws a **triangle list** (the only primitive type), indexed if the buffer has an index buffer; a `primCount` of 0 means "everything";
4. disables the vertex buffer.

`Clear()` clears color, plus depth if a depth surface is set, plus stencil if that surface is `D24S8`. It does not flush pending render states first.

### Device loss and reset (D3D9)

`D3DPOOL_DEFAULT` resources do not survive a device reset, so the engine releases and recreates them.

- `BeginFrame()` calls `TestCooperativeLevel()`. On `D3DERR_DEVICELOST` it sets `DS_NOT_READY`, sleeps 1 ms and returns `false`. On `D3DERR_DEVICENOTRESET` it runs the reset sequence.
- `SetDisplayResolution()` runs the same sequence when a present parameter changes:
  `ResourceManager::UnbindAll()` → `IDirect3DDevice9::Reset()` (up to 3 attempts) → `ResourceManager::BindAll()` → `SamplerState::Reset()` → `RenderState::Reset()`.

Consequences:

- Render states and sampler states return to their defaults. Set them again every frame, or after a resize.
- Buffers, textures and vertex declarations are rebuilt from the CPU shadow copy. **Render target contents are lost.**
- Shader programs are not rebound; they survive a reset.
- A new resource type that holds a `D3DPOOL_DEFAULT` object must be added to `UnbindAll()` and `BindAll()`, or `Reset()` fails.

`SetDisplayResolution()` quirks:

- its return value does not report whether the reset succeeded;
- a change of `offset` alone is ignored, because the offset is not part of the present parameters that are compared.

### Shutdown

Release application objects that hold handles or pointers, then `Renderer::DestroyInstance()`. It releases every remaining resource.

## 8. Backends

The backend is chosen at run time by the `API` value passed to `Renderer::CreateInstance()`.

| `API` | Renderer class | Code | Used by |
|---|---|---|---|
| `API_D3D9` | `RendererD3D9` | `src/backends/d3d9/` | GITechDemo |
| `API_D3D9On12` | `RendererD3D9On12` | `src/backends/d3d9/` | experimental |
| `API_NULL` | `RendererNULL` | `src/backends/null/` | the asset tools |

Each backend provides a subclass of `Renderer`, `ResourceManager`, `RenderState`, `SamplerState`, `Profiler`, `ShaderProgram`, `Texture`, `RenderTarget`, `VertexBuffer`, `IndexBuffer` and `VertexFormat`. The `ResourceManager` subclass is the factory: it implements the pure virtual `Create*` methods, which construct that backend's resource classes. `ShaderInput` and `Model` have no backend subclass.

### Direct3D 9

**Errors.** `S3D_VALIDATE_HRESULT` (`RendererD3D9.h`) logs and asserts in `_DEBUG` builds and does nothing otherwise. Release builds mostly carry on after a failed call.

**Device access.** Backend code reaches the device through `RendererD3D9::GetInstance()`, which is valid for both D3D9 APIs.

**Memory pools.** `BU_TEXTURE` textures use `D3DPOOL_MANAGED`. Everything else (dynamic textures, render targets, depth textures, all vertex and index buffers) uses `D3DPOOL_DEFAULT`.

**Locking** (`BufferLockingD3D9` in `MappingsD3D9.cpp`). `BL_WRITE_ONLY` maps to `D3DLOCK_DISCARD`. Upload is a full copy of the shadow copy.

**State caching.** `RenderStateD3D9` and `SamplerStateD3D9` keep a copy of the device state and only call `SetRenderState()` / `SetSamplerState()` for values that changed. Code that changes device state behind their back breaks the cache. An anisotropy above 1 overrides the min filter with anisotropic filtering.

**Projection matrices.** `CreatePerspectiveMatrix()`, `CreateInfinitePerspectiveMatrix()` and `CreateOrthographicMatrix()` build left-handed matrices with a [0, 1] depth range. `Renderer::ConvertOGLProjMatToD3D()` converts an OpenGL-style matrix.

**Shaders** (`ShaderProgramD3D9`):

- compiled **at run time** from HLSL source with `D3DXCompileShaderFromFile`; the source files must ship with the application;
- profiles `vs_3_0` and `ps_3_0`; default entry points `vsmain` and `psmain`;
- predefined macros: `VERTEX` or `PIXEL`, `HLSL`, `D3D9`, plus `DEBUG` (with debug info) in `_DEBUG` and `_PROFILE` builds; full optimisation (`O3`) outside `_DEBUG`;
- the constant table comes from D3DX reflection. Constants inside structs must map to float registers;
- compile errors are kept in `GetCompilationErrors()`. `CreateShaderProgram()` returns a handle even when compilation failed, so check that string.

**Render targets** (`RenderTargetD3D9`):

- enabling the first target saves the back buffer's color and depth surfaces; disabling the last one restores them;
- 2D render targets with `mipCount != 1` use `D3DUSAGE_AUTOGENMIPMAP`;
- `CopyColorBuffer()` goes through `GetRenderTargetData()` into system memory (it stalls the GPU). It fills only mip 0 of the destination texture's **shadow copy**, without uploading it, and must be called with no render target active.

**Profiler** (`ProfilerD3D9`). Markers are `D3DPERF_BeginEvent` / `EndEvent` (visible in graphics debuggers). GPU timing uses timestamp queries inside a per-frame disjoint query; disjoint results are dropped.

### Direct3D 9On12

`RendererD3D9On12` derives from `RendererD3D9` and replaces only:

- `CreateDriver()`: picks the first DXGI hardware adapter with feature level 11_0, creates a D3D12 device (with the debug layer in `_DEBUG`) and passes it to `Direct3DCreate9On12`, loaded from `d3d9.dll` at run time;
- `ValidateDevice()`: checks for `IDirect3DDevice9On12`.

Everything else is inherited. Because `d3d12.lib` is linked normally, the engine DLL requires Windows 10 even when this backend is not used. It is compiled when `ENABLE_D3D9_ON_12` (default 1, `ResourceData.h`) is set. That macro also changes the values in the public `API` enum, so the engine and the client must agree on it.

### NULL

A backend that never touches a GPU. `ModelCompiler` and `TextureCompiler` use it so that they can build `Model` and `Texture` objects and serialize them:

```cpp
Renderer::CreateInstance(API_NULL);
Renderer::GetInstance()->Initialize(nullptr);
```

- Resources keep their shadow copies, so creating, filling and saving them works.
- Binding, drawing and state changes do nothing. `ShaderProgramNULL` does not compile and has no constants.
- Pixel format validation and the render target count check are skipped.
- Its matrix functions use GMTL's OpenGL conventions, so they do **not** match the D3D9 backend.

## 9. Threading model

One renderer, one rendering thread. Only resource bookkeeping is designed for concurrent use.

| Area | Protection |
|---|---|
| `ResourceManager` pools | `ResourcePool` (`include/Synesthesia3D/utils/ResourcePool.h`), one `std::shared_mutex` per resource type |
| `Profiler` | a `std::recursive_mutex` |
| D3D9 device | created with `D3DCREATE_MULTITHREADED` |
| resource objects, render and sampler state | none |

- GITechDemo creates resources from one worker thread per CPU core (`CreateModel()`, `CreateTexture()` and so on) while the window thread keeps pumping messages.
- A resource object must be used by one thread at a time.
- `Get*` releases the pool's lock before returning the raw pointer, so releasing a resource on one thread while another uses it is a use-after-free.
- "Find, then create if missing" is not atomic.
- `BindAll()` and `UnbindAll()` hold a pool's lock while they call the resources' `Bind()` or `Unbind()`, so these must not create or release resources of their own type. Destructors run outside the lock.
- Initialization, drawing, `SetDisplayResolution()` and `DestroyInstance()` belong on the window thread, with no loaders running.

## 10. Serialization

Stream operators are in `src/core/ResourceSerialization.cpp`; loading is in `ResourceManager::CreateTexture(path)` and `CreateModel(path)` in `src/core/ResourceManager.cpp`. The exported `operator<<` for `Model` and `Texture` is what the tools use to write the files.

### Container (both file types)

| Field | Size | `.s3dtex` | `.s3dmdl` |
|---|---|---|---|
| magic | 11 bytes | `S3D_TEXTURE_FILE_HEADER` (`\x89S3DTEX\r\n\x1a\n`) | `S3D_MODEL_FILE_HEADER` (`\x89S3DMDL\r\n\x1a\n`) |
| version | u32 | `S3D_TEXTURE_FILE_VERSION` = 1 | `S3D_MODEL_FILE_VERSION` = 1 |
| compressed size | u32 | | |
| decompressed size | u32 | | |
| payload | compressed size | one LZ4 block | one LZ4 block |

The tools compress with `LZ4_compress_HC`; the engine decompresses with `LZ4_decompress_fast`. That function trusts the stored size, so only load asset files you produced.

All fields are raw little-endian memory: enums are 4 bytes, `bool` is 1 byte, `Vec3f` is 12 bytes. Strings are a u32 length followed by the characters, without a terminator.

### Texture payload

1. `Buffer`: element count, element size, `BufferUsage`, byte size (all u32), then the data.
2. `PixelFormat`, `TextureType`, mip count, dimension count.
3. For each mip: dimensions (`Vec<unsigned int, 3>`).
4. For each mip: byte size. Then for each mip: byte offset.

Sampler settings and the source path are not stored. Deserialization ends by calling `Texture::Bind()`.

### Model payload

1. Name, mesh count.
2. For each mesh:
   - name;
   - `VertexFormat`: attribute count, then per element offset, type, semantic, semantic index, then the stride;
   - `IndexBuffer`: `Buffer` block, then `IndexBufferFormat`;
   - `VertexBuffer`: `Buffer` block;
   - material index.
3. Material count.
4. For each `Model::Material`: name, `bTwoSided`, `eShadingModel`, `bEnableWireframe`, `eBlendMode`, six floats (opacity, bump scaling, shininess, reflectivity, shininess strength, refraction index), six `Vec3f` colors (diffuse, ambient, specular, emissive, transparent, reflective), texture count, then each `Model::TextureDesc`: file path, type, stack index, UV channel, blend op, mapping, blend factor, map mode U, map mode V.

Loading a mesh creates and binds the three resources through the `ResourceManager`.

**Changing anything serialized** (these structs, `PixelFormat`, the vertex enums) means bumping the version constant and recompiling all assets with the tools. There is no backward compatibility.

## 11. Utilities

| File | Visibility | Contents |
|---|---|---|
| `include/Synesthesia3D/utils/Hash.h` | public | `S3DHASH("...")`, for hashing constant names once instead of comparing strings |
| `include/Synesthesia3D/utils/ResourcePool.h` | public | `ResourcePool`, the locked storage behind the handles of `ResourceManager` |
| `include/Synesthesia3D/utils/ThreadSafeList.h` | public | a list behind a `std::shared_mutex`, with `Reader` and `Writer` guards. Only used by clients |
| `include/Synesthesia3D/utils/HalfFloat.h`, `src/utils/HalfFloat.cpp` | public | `HalfFloat` (`s3dHalf`), a 16-bit float |
| `include/Synesthesia3D/utils/ColorUtility.h`, `src/utils/ColorUtility.cpp` | public | packing helpers and per-format conversion to and from `Vec4f` |
| `src/utils/Debug.h`, `Debug.cpp` | private | `S3D_DBGPRINT`, printed with `OutputDebugString` in `_DEBUG` builds only |
| `src/stdafx.h` | private | precompiled header: Windows headers, `<vld.h>` in `_DEBUG`, `<assert.h>`, `<malloc.h>` |

`HalfFloat` conversion clamps instead of producing infinity, and maps very small values, **including 0.0**, to the smallest normal half rather than zero.

`ColorUtility::ConvertFrom[format]` and `ConvertTo[format]` are function tables indexed by `PixelFormat`. They work on a `Vec4f` array in RGBA order with one element per texel. Entries for `PF_NONE` and the depth formats are null.

- DXT3 and DXT5 are not implemented in either direction (`assert(false)`).
- DXT1 decompression and compression need dimensions that are multiples of 4.
- DXT1 compression uses the height as the row pitch, so it is only correct for square images (see [KNOWN_ISSUES.md](KNOWN_ISSUES.md)).

`Debug.h` also defines `assert` as a no-op if nothing else has defined it.

## 12. Tools

`Synesthesia3DTools.sln` builds two offline converters that turn source assets into the engine's binary formats (section 10). Both link to the engine DLL and run it with the NULL backend.

| | `ModelCompiler` | `TextureCompiler` |
|---|---|---|
| project | `tools/ModelCompiler_win.vcxproj` | `tools/TextureCompiler_win.vcxproj` |
| sources | `tools/modelcompiler/` | `tools/texturecompiler/` |
| import library | Assimp (`tools/external/assimp`) | DevIL (`tools/external/devil`) |
| output | `.s3dmdl` | `.s3dtex` |

Shared code is `tools/common/Logging.h` (`Synesthesia3DTools::mstream`, which writes to a log file, the console and, in `_DEBUG`, the debugger).

The tool projects and `Synesthesia3DTools.sln` have only `Debug` and `Release`.

### Command lines

The input file is always the **last** argument.

```text
ModelCompiler   [-q] [-d out\dir] [-log log\dir] path\to\model.ext
TextureCompiler [-q] [-f FORMAT] [-mip N] [-d out\dir] [-log log\dir] path\to\texture.ext
```

- `-q`: no console output.
- `-d`: output directory. Without it the output is `Out\Models\<name>\` or `Out\Textures\<name>\`.
- `-log`: log directory, default `Logs`.
- `-f`: target pixel format, a `PixelFormat` name without `PF_` (for example `A8R8G8B8`, `DXT1`). Default: the source's format.
- `-mip`: mip level count; 0 (default) is a full chain, 1 is none.

The `-d` directory is created through `system("if not exist ... mkdir ...")` with the path unquoted, so paths containing spaces or shell metacharacters do not work.

### ModelCompiler pipeline

1. Assimp import with `aiProcessPreset_TargetRealtime_MaxQuality | aiProcess_ConvertToLeftHanded | aiProcess_OptimizeGraph`, without `aiProcess_FindDegenerates`.
2. Per mesh, a vertex format is built from what the mesh has: position, normal (`FLOAT3`), texture coordinates (`FLOAT1`-`FLOAT3` per channel), colors (`UBYTE4`), tangent and binormal (`FLOAT3`).
3. A 16-bit index buffer, or 32-bit above 65535 indices. Faces that are not triangles are skipped with a warning.
4. Material properties and texture references are copied. **Textures are not converted**: run `TextureCompiler` on each one. The client looks for `<model directory>/<texture path with .s3dtex extension>`.

Material enum values are cast directly from Assimp's, so `Model::Material` and `Model::TextureDesc` enums must stay in Assimp's order.

### TextureCompiler pipeline

1. Load with DevIL; map its format to a `PixelFormat` (`TextureCompiler::GetPixelFormat()`). RGB-ordered sources are swizzled and images with a lower-left origin are flipped.
2. The texture type comes from the image: cube map, else 1D if the height is 1, else 2D if the depth is 1, else 3D.
3. Copy mip 0 as is when the format is unchanged, otherwise convert through `ColorUtility`.
4. Generate mips on the CPU, serialize, compress.

In `_DEBUG` builds each tool reloads its output and checks it against what it wrote.

Error handling is weak: failures are logged, but the process exit code is always 0.

## 13. How to make common changes

General rules:

- Folder names are lowercase. File names have no `S3D` prefix.
- Public headers go in `include/Synesthesia3D/`, private ones in `src/`.
- Source files have no licence header.
- Files use CRLF line endings, and some have a UTF-8 BOM. Keep both.

### Add a source file

1. Put it in the right folder.
2. Add it to `Synesthesia3D.vcxitems` **and** `Synesthesia3D.vcxitems.filters` (paths start with `$(MSBuildThisFileDirectory)`).
3. Start a `.cpp` with `#include "stdafx.h"`.
4. Build at least one Debug and one Release configuration.

### Add to the public API

1. Declare it in a header under `include/Synesthesia3D/`, marked `SYNESTHESIA3D_DLL`.
2. Implement it in `src/core/`; add backend overrides if behaviour depends on the API.
3. Keep private headers out of the public one.
4. Build the client too.

### Add a resource type

1. Public class in `include/`, shared logic in `src/core/`, subclasses in **both** backends.
2. In `ResourceManager`: a `ResourcePool`, pure virtual `Create*`, `Get*`, `Release*`, and `Create*` in both backend managers.
3. Include it in `ReleaseAll()`, and in `UnbindAll()` / `BindAll()` if it holds device objects.

### Add a backend

1. Add a value to `API` (`ResourceData.h`) and cases to `Renderer::CreateInstance()` and `GetAPIName()`.
2. Subclass all the classes listed in section 8.
3. Review the `API_NULL` special cases in `src/core/`, and the code assumptions that are D3D shaped: constant register layout in `ShaderInput`, HLSL reflection types, the pixel format list.

### Add a pixel format

Append to `PixelFormat` (inserting in the middle breaks existing `.s3dtex` files), then update:

- the per-format tables in `src/core/Texture.cpp`;
- `Renderer::GetEnumString(PixelFormat)`;
- the format table in `MappingsD3D9.cpp`;
- `ColorUtility::ConvertFrom` and `ConvertTo`;
- the `-f` parsing and help text in `TextureCompiler`.

## 14. Portability and known issues

Known defects are listed in [KNOWN_ISSUES.md](KNOWN_ISSUES.md). Check it before relying on an API that behaves oddly.

### Portability (Linux and CMake)

A port is intended. What currently ties the code to Windows and MSVC:

- the only real backend is Direct3D 9 with D3DX (runtime HLSL compilation and reflection);
- `__declspec(dllexport/dllimport)`, `__FUNCSIG__`, `_BitScanReverse`, `DllMain`;
- `<windows.h>` in `src/stdafx.h`, and Win32 types and calls in core code and tools (`OutputDebugString`, `GetTickCount64`, `CreateDirectoryA`, `_splitpath_s`);
- serialization writes raw memory, so file layout depends on type sizes and endianness;
- `s3dDword` is `unsigned long`, which is 64 bits on 64-bit Linux;
- the build is Visual Studio only; `external/` holds Windows binaries.

The folder layout (`include/`, `src/`, `external/`, `tools/`, `build/`) was chosen to map directly to CMake targets. The `port/linux` branch is old and should be ignored.
