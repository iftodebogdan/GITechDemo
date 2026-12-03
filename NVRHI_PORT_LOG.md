# NVRHI Port Log

Working log of the port of the Synesthesia3D renderer (used by GITechDemo) from D3D9 to NVRHI (D3D12 first, then D3D11/Vulkan).
It is written so that a new session (human or AI) can pick up the work without re-deriving the context.

## How to maintain this document

- Every change to the codebase gets documented here: **what** changed and **why**. Code diffs are only included when they are needed to explain something (git already has the diffs).
- The log is split into **one section per commit**, oldest first. Each section is titled with a short description of the work (no commit hashes). It starts with a short summary written like a git commit message (subject line + short body), followed by the details.
- The last section describes the work going into the next commit. Before updating the log, check whether that section has been committed in the meantime, with `git diff HEAD -- Code/Synesthesia3D/NVRHI/NVRHI_PORT_LOG.md` (or `git show HEAD:Code/Synesthesia3D/NVRHI/NVRHI_PORT_LOG.md`).
  - If it has been committed, start a new section at the end for the new work.
  - If it hasn't, keep appending to it, and update its title and summary if the scope changed.
- Refer to other sections by their titles, not by commit hashes. The commit for a section can be found from its summary, or by diffing the log.
- The section summaries are used as the commit messages, and can be as detailed as needed. The commits written by the repo owner (the baseline) have terse messages.
- Keep [Current state](#current-state-read-this-first) up to date: it is the entry point for new sessions. Sections below it are history.

---

## Current state (read this first)

### Goal and constraints

- **Goal:** run the unmodified GITechDemo client (`Code/AppMain/GITechDemo`, render passes and `Data/shaders`) on `API_NVRHI_D3D12`, with frames matching the D3D9 backend at comparable performance. D3D9 debugging tools no longer work, which is the main motivation. Long term, the client code and shaders become a teaching exercise ("reimplement the client").
- **Entry point:** `Code/AppMain/GITechDemo/GITechDemo.cpp`, `Renderer::CreateInstance(API_NVRHI_D3D12)`. Switch to `API_D3D9` there to compare against the reference backend (D3D9 must keep working).
- **Where changes go:** `Code/Synesthesia3D/NVRHI/`. `Code/Synesthesia3D/Base/` (the abstract API, fully documented in its headers) only under exceptional circumstances and only if D3D9 compatibility is guaranteed. So far `Base/` is untouched.
- **Do not modify `Code/Synesthesia3D/External/NVRHI`:** it is prebuilt (`External/NVRHI/bin`, `lib`) and the owner wants to stay on baseline NVRHI. Work around NVRHI limitations in the backend and `assert` where the workaround can't cover a case.
- **Client/shader changes** are kept to a minimum and must stay D3D9-compatible. They are listed explicitly in each section.
- **Priorities after "it renders correctly":** GPU profiler timings (by far the highest) > window resize polish > exclusive fullscreen > NVRHI D3D11 backend. Vulkan would require shader source edits (see below).

### Solution / build

- `Code/Solutions/GITechDemo.sln`; solution platforms are `Windows_x64` / `Windows_x86`, configurations `Debug`, `Profile`, `Release`.
  Command line: `MSBuild.exe Code\Solutions\GITechDemo.sln /m /p:Configuration=Debug /p:Platform=Windows_x64`.
- Synesthesia3D is a DLL. NVRHI files are listed in `Code/Synesthesia3D/Synesthesia3D.vcxitems`. Warnings are treated as errors.
- NVRHI is only enabled on x64 (`ENABLE_NVRHI*` in `Base/ResourceData.h`).
- Libraries linked through `#pragma comment`: NVRHI (`RendererNVRHI.cpp`), `d3d12`/`dxgi` (`RendererNVRHID3D12.cpp`), `d3dcompiler` and `dxguid` (`ShaderProgramNVRHI.cpp`, `RendererNVRHI.cpp`).
- Run with the working directory set to `Data/`. Output goes to `Bin/x64/<Config>/GITechDemo/`.
- `Profile` = optimized build with profile markers (`ENABLE_PROFILE_MARKERS`) and no D3D12 debug layer. Use it for PIX captures.
  `Debug` = D3D12 debug layer + GPU-based validation + NVRHI validation layer (slow: ~100 ms/frame at 1440p).

### Backend architecture (Code/Synesthesia3D/NVRHI)

| File | Responsibility |
|---|---|
| `RendererNVRHI.*` | API-agnostic NVRHI renderer: frame begin/end, upload command list (`ExecuteCommands`), draw state tracking (active VS/PS, texture slots, viewport), `DrawVertexBuffer`, `Clear`, caches (pipelines, binding sets, samplers), dummy resources, mip generation, internal shader compilation. |
| `RendererNVRHID3D12.*` | D3D12 device, queues, swap chain (flip discard, `RGBA8_UNORM`), back buffer framebuffers (linear + sRGB views), present, frame pacing (fence events per back buffer), resize, device caps (display modes, pixel formats). |
| `ShaderProgramNVRHI.*` | Runtime FXC compilation, D3D11 shader reflection, SM3→SM5 constant repacking, per-stage binding layouts, volatile constant buffers. |
| `TextureNVRHI.*` | Texture creation/upload, typeless resources for sRGB/depth views, mip-dirty tracking for render targets, cached mip generation framebuffers/binding sets. |
| `RenderTargetNVRHI.*` | Render target stack integration; framebuffers created lazily, linear + sRGB variants, rebuilt when the attachments' GPU resources change. |
| `VertexFormatNVRHI.*` | Input layouts per (vertex format, vertex shader), with dummy elements for shader inputs not provided by the vertex format. |
| `VertexBufferNVRHI.*`, `IndexBufferNVRHI.*` | GPU buffers, uploaded from the CPU copy (owned by the base `Buffer`) on `Update()`. |
| `RenderStateNVRHI.*` | Converts base render state into `nvrhi::RenderState` + hash; scissor rectangle. |
| `SamplerStateNVRHI.*` | Converts per-slot sampler state into cached `nvrhi::ISampler`s. |
| `ProfilerNVRHI.*` | PIX markers only (`beginMarker`/`endMarker`). GPU timings: TODO. |
| `MappingsNVRHI.*` | Format/enum mapping tables, sRGB format variants. |

Key design points (details in the history sections):
- **Shaders:** D3D9-style HLSL (`sampler2D`, `tex2D`, ...) is compiled with FXC (`D3DCompileFromFile`) to `vs_5_0`/`ps_5_0` with `D3DCOMPILE_ENABLE_BACKWARDS_COMPATIBILITY`. Defines are `HLSL`, `VERTEX`/`PIXEL`, `DEBUG` (Debug/Profile) and `NVRHI`; **`D3D9` must not be defined** (it enables the half-pixel offset fix-up). DXC can't compile these shaders without source edits, hence Vulkan requires shader changes.
- **Constants:** each `cbuffer XResourceTable { XConstantTable XParams; }` variable is reported to the base API as one `IT_STRUCT`/`RT_FLOAT4` constant sized like the SM3 register image (every scalar/vector/matrix column = one 16 byte register, which is the layout the client's C++ structs use). `SetFloat()` repacks it into the SM5 layout using a table built from reflection, converting float→int/uint/bool where the HLSL type requires it. The register index of such a constant is an opaque handle (index in the program's reflection table).
- **Samplers:** with `/Gec`, FXC splits each `samplerXD` into a sampler (`s#`) and a texture (`t#`) with independent numbering. The `s#` numbering matches the D3D9 sampler registers, so the base API sees `s#` as the register index (used by `Texture::Enable()` and `SamplerState`), and the backend maps `s#` to `t#` internally.
- **Draw:** state is resolved at `DrawVertexBuffer()` time: input layout (VF + VS) → binding sets per stage (VS layout, PS layout) → pipeline (keyed on shaders, input layout, framebuffer formats, render state hash) → `GraphicsState` → draw.

### Verification tooling

- **Debug harness** in `Tools/DebugHarness/` (part of the repo; usage in its `README.md`). Its `Output/` folder is git-ignored. It's a Win32 debug-API "debugger" written in C# (`DebugHarness.cs`), driven by `run.ps1`:
  `Tools\DebugHarness\run.ps1 -Config Debug -ShotSeconds 60 -CloseSeconds 75 [-ResizeSeconds 50] [-Tag name]`
  - Logs `OutputDebugString` output (D3D12 debug layer, NVRHI validation, `S3D_DBGPRINT`) to `Tools/DebugHarness/Output/log_<Tag>.txt`.
  - Continues past debug-layer breaks (exception `0x87A`) and breakpoints.
  - Logs and dismisses CRT assert dialogs.
  - Logs symbolized call stacks and the faulting module on exceptions.
  - Can resize the window, take a screenshot (`PrintWindow` with `PW_RENDERFULLCONTENT`; works for the D3D12 flip-model swap chain only, D3D9 windows come out blank) and close the app.
- **PIX** (installed: `C:\Program Files\Microsoft PIX\2603.25\pixtool.exe`). Workflow:
  - Capture: `pixtool launch <exe> --working-directory=<repo>\Data take-capture --open save-capture cap.wpix save-event-list events.csv`.
    The capture is taken as soon as the first frames are presented (~10 s after launch in Profile), i.e. before temporal effects (auto exposure, autofocus) have converged.
  - Find draws: `Tools\DebugHarness\events.ps1 -Csv events.csv -Marker "<pass name>"` lists the draws under a profile marker, with their global IDs.
  - Dump render targets: `pixtool open-capture cap.wpix save-resource out.png --global-id=<ID> [--rtv=N]`. Use `.dds` for raw float data. The `--marker` option is rejected by this PIX version.
  - Scan for NaN/Inf: `Add-Type -Path Tools\DebugHarness\DdsScan.cs; [DdsScan]::Scan("rt.dds", <channels>)` (16 bit float DDS).
- GDI screen grabs (`CopyFromScreen`) only show the desktop wallpaper in this environment, so **D3D9 reference images can't be captured automatically**. Visual comparison against D3D9 has to be done by the owner.

### Known limitations / TODO

- **GPU profiler timings** not implemented. The GPU column in the UI shows 0.000.
- **Exclusive fullscreen** is ignored (`SetDisplayResolution()` only handles size/vsync). `GetDisplayRefreshRate()` returns 0.
- `RenderTargetNVRHI::CopyColorBuffer()` asserts (unused by the client; would need a staging-texture readback).
- Alpha test (`RenderState::SetAlphaTestEnabled`) only prints a warning. The client uses `clip()` instead.
- `VAT_SHORT2/4` vertex attributes assert (D3D9 expands them to float; there's no DXGI equivalent).
- NVRHI derives D3D12 semantic indices from attribute array positions; non-contiguous semantic indices assert (see `VertexFormatNVRHI.cpp`).
- Visual parity with D3D9 is **not yet confirmed by the owner** (exposure, sRGB handling of the colour-grading LUT, UI alignment).
- On exit, Visual Leak Detector (Debug builds) reports one leak inside `D3D12SDKLayers.dll` and then hits a first-chance access violation inside `vld_x64.dll` itself. It's not in our code and the process exits normally.

---

## Baseline (owner)

Initial state of the repository (D3D9 backend working; NVRHI backend skeleton where only texture loading was confirmed functional). No changes from this log.

---

## Implement NVRHI D3D12 backend (first pass)

```
Implement the NVRHI D3D12 backend for the GITechDemo client

Complete the NVRHI backend skeleton so that the unmodified client renders
its full frame on D3D12: runtime shader compilation and reflection, draw
path with pipeline/binding/sampler caches, render targets, sRGB views,
auto-generated mips, swap chain sizing and frame pacing.

Also move the UI's half-pixel offset into its shader and guard a 0/0 in
the BRDF which turns into NaN on SM5 (both D3D9-compatible).
```

### Investigation summary (why things are the way they are)

Findings from reading Base/, D3D9/ and the client before writing code:

- **Frame loop** (`Code/AppMain/Framework/Windows/FrameworkWin.cpp`, `GITechDemo.cpp`):
  - Present is deferred: `Draw()` calls `SwapBuffers()` at the start of the *next* frame if the device is `DS_PRESENTING`, then `BeginFrame()` / `RenderScheme::Draw()` / `EndFrame()`.
  - `SetDisplayResolution()` is called from `Update()` (outside Begin/EndFrame, possibly while `DS_PRESENTING`) on the first frame and whenever the client rect changes.
  - Resources are loaded on worker thread 0 (for NVRHI the client restricts loading to a single thread). Rendering doesn't start until loading is done (`bAppRdy`).
  - After loading, the client calls `ResourceManager::UnbindAll()` + `BindAll()`, so `Unbind`/`Bind` must truly release and recreate GPU resources.
- **The client indexes `DeviceCaps::arrSupportedScreenFormats`** (filtered by `GetBackBufferFormat()`) without bounds checks, so the list must be non-empty and its pixel format must match the back buffer format.
- **Constants:** all shader constants are structs inside cbuffers (`CBUFFER_RESOURCE` in `Data/shaders/Common.hlsli`).
  - On the C++ side every `GPU_*` scalar/vector is a `Vec4f` and every matrix is `Matrix<float, R, 4>`, i.e. the SM3 register layout. SM5 packing differs (e.g. `UtilsParams.RenderTargetInvSize` is at offset 248 in SM5 vs 256 in C++).
  - `GPU_int`/`GPU_uint` members (BRDF model, bloom kernel, downsample factor, SSR mip count, UI switches) are stored as floats on the C++ side.
  - The client binds constants by name hash (`Shader::Init` in `Code/AppMain/GITechDemo/Resources/RenderResource.cpp`), so reflection must report the cbuffer *variable* name (e.g. `FrameParams`) with `IT_STRUCT`, and sampler names with `IT_SAMPLER1D/2D/3D/CUBE`.
- **Shaders:** FXC SM5 with `/Gec` compiles all 58 entry points. DXC fails (`sampler2D` unsupported, static struct members in shared headers, a case label jump in `UI.hlsl`).
- **D3D9 behaviours the client relies on:**
  - enabling a render target resets the viewport;
  - render targets created with mips get their mips auto-generated (SSR and ASCII passes);
  - depth-only render targets get a dummy `PF_NONE` colour buffer (`Base/RenderTarget.cpp`);
  - INTZ depth is sampled as a texture;
  - sRGB read/write is toggled at runtime per texture/draw;
  - blend factors are shared between colour and alpha;
  - render target contents persist across frames (temporal passes).
- **Vertex inputs:** most full-screen vertex shaders declare a `TEXCOORD0` input that the full-screen triangle's vertex format doesn't provide. D3D12 requires every shader input to be present in the input layout.
- **Half-pixel offset:** handled in HLSL by `PatchVSOutputPositionForHalfPixelOffset()` (`Data/shaders/Utils.hlsli`), active only when `D3D9` is defined. The exception is the UI, which baked the offset into its C++ projection matrix.

### Changes per file

**`MappingsNVRHI.*`**
- `PF_INTZ` → `D24S8` (was `D32`). `D24S8` is created typeless (R24G8) so it can be sampled through an `R24_UNORM_X8` SRV.
- `PF_A8R8G8B8` → `BGRA8_UNORM` (D3D9 memory layout), `PF_A8B8G8R8` → `RGBA8_UNORM`.
- Luminance formats map to red-channel formats. The shaders only read `.r`, so D3D9's luminance replication doesn't matter.
- `VAT_UBYTE4` → `BGRA8_UNORM` (equivalent of `D3DDECLTYPE_D3DCOLOR`; was `RGBA8_UINT`).
- Cube face mapping made identity (matches the texture compiler and D3D9).
- Added `IndexBufferFormatNVRHI`, `GetSRGBFormatNVRHI()`/`HasSRGBFormatNVRHI()`, and blend/compare/stencil/cull/fill/address-mode mapping functions.
- **TT_1D maps to `Texture2D`**: FXC's backwards compatibility mode turns `sampler1D` into a `Texture2D` resource, so 1D textures are created as W×1 2D textures to match (found during testing, see below).
- Blend factor note: D3D12 doesn't allow colour factors for the alpha channel, so `BlendAlphaNVRHI()` maps `*COLOR` factors to their `*ALPHA` equivalents (what D3D9 does implicitly).
- Cull: D3D9 treats clockwise as front-facing, so `CULL_CCW` → `Back` and `CULL_CW` → `Front`, with `frontCounterClockwise = false`.

**`RendererNVRHI.*`** (core)
- `Initialize()` no longer calls `BeginFrame()`. Instead it creates a separate upload command list.
- `ExecuteCommands(fn)` records into the frame command list when a frame is being recorded on the render thread. Otherwise it records into the upload list, executes it immediately (under a mutex) and runs garbage collection. All texture/buffer uploads go through it.
- `BeginFrame()`: waits for the back buffer (`WaitForBackBuffer()`), increments the frame index, opens the frame list, resets the viewport if the back buffer is the active target. `EndFrame()`: closes and executes the list, and periodically purges unused binding sets (lifetime: 120 frames).
- Draw state:
  - active VS/PS (set by `ShaderProgramNVRHI::Enable/Disable`);
  - 16 bound texture slots (set by `TextureNVRHI::Enable/Disable`, cleared when a texture is destroyed);
  - viewport. `OnRenderTargetChanged()` resets it to the full target size, which is what D3D9's `SetRenderTarget` does.
- `DrawVertexBuffer()`:
  1. Flushes sampler/render state.
  2. Gets the input layout for (vertex format, VS).
  3. Builds/caches a binding set per stage: volatile CBs are written when dirty or not yet written in this frame (NVRHI requires them to be written in every command list); SRVs of bound textures (or dummy 1×1 textures) use the sRGB format if the slot's sRGB read flag is set, and are limited to mip 0 for `*_MIP_NONE` filters.
  4. Builds/caches the pipeline. Depth is forced off when the framebuffer has no depth attachment, like D3D9 without a depth surface.
  5. Sets the graphics state (zero vertex buffer in slot 1 when needed, blend constant, dynamic stencil ref) and draws (`drawIndexed` with base vertex = `vtxOffset`, start index = `idxOffset`).
- A texture that is both sampled and bound as a render target is replaced with a dummy texture, with a warning. It's undefined behaviour on D3D9 too, and would cause resource state conflicts on D3D12.
- `Clear()` clears all colour attachments and depth/stencil of the active framebuffer. It is not limited to the viewport/scissor like D3D9; the client always clears full targets.
- Mip generation (`GenerateMips()`):
  - Uses an internal full-screen-triangle shader pair compiled from an embedded HLSL string. Each mip is rendered from the previous one with a linear-clamp sampler.
  - Render targets mark their mipped colour textures dirty on `Enable()`. Mips are regenerated lazily when such a texture is next bound for sampling.
- Caches use 64-bit FNV hashes plus full key vectors (protection against collisions). Keys contain NVRHI object pointers, which is safe because the cached objects hold references to those objects (so their addresses can't be reused).
- `SetDisplayResolution()` stores vsync, presents a pending frame, resizes the back buffers and then recreates only the textures sized relative to the back buffer (`RebindDynamicRenderTargets()`). Fullscreen is ignored.
- `CheckDeviceCaps()` fills the capability booleans (feature level 11+ guarantees, mips "auto-generated" through emulation).
- `ReleaseDeviceObjects()` must be called by the derived class before destroying the device.

**`RendererNVRHID3D12.*`**
- The swap chain is created with the window's client size (was hard-coded 1920×1080) in `RGBA8_UNORM`.
  - Per back buffer there are two framebuffers: linear, and sRGB through an `RGBA8_UNORM_SRGB` view (flip model allows it). No depth attachment.
  - `GetBackBufferFormat()` returns `PF_A8B8G8R8`.
- Frame pacing: `WaitForBackBuffer()` waits on the fence event of the current back buffer. The events were signalled before, but never waited on. Garbage collection runs after each present.
- `ResizeBackBuffers()` added (waits for idle, releases buffers and framebuffers, `ResizeBuffers`, recreates them).
- Device caps:
  - display modes are enumerated for the back buffer format only (with a fallback mode if none are found);
  - the pixel-format support loop was fixed (off-by-one in the usage table, `|` instead of requiring both flags, `PF_NONE` handling, typeless depth formats);
  - `PF_NONE` is reported as a valid render target format (dummy colour buffers);
  - `PF_R8G8B8` is not reported, so programmatic 24-bit textures fall back through `Texture::ValidatePixelFormat()`; file textures in that format are expanded on upload.
- The NVRHI message callback only asserts on errors (not warnings).
- `D3D12_MESSAGE_ID_CREATEGRAPHICSPIPELINESTATE_RENDERTARGETVIEW_NOT_SET` was added to the debug layer deny list: depth-only passes use pixel shaders that output colour (the D3D9 dummy colour buffer pattern).
- The destructor calls `ReleaseDeviceObjects()` before destroying the device.

**`ShaderProgramNVRHI.*`**
- `Compile()`:
  - `D3DCompileFromFile` with the standard include handler. Entry points default to `vsmain`/`psmain`. Flags: `/Gec`; plus `DEBUG|SKIP_OPTIMIZATION` in Debug, `DEBUG|O3` in Profile, `O3` in Release. Compiler output goes to `m_szErrors` and the debug output.
  - The source is also run through `D3DPreprocess`, so that `sampler1D` declarations can be recovered (FXC reports them as 2D textures).
- `Reflect()`:
  - cbuffers → `ConstantBuffer` (b#, SM5 size, CPU copy, volatile `nvrhi::Buffer`); each variable → `Constant` with its repack table.
  - Samplers are matched by name with their textures.
  - The vertex shader input signature is recorded for input layout creation.
  - The repack table is built by walking `ID3D11ShaderReflectionType` recursively: scalar/vector = 1 register per array element; column-major matrix = 1 register per column; row-major = 1 per row; structs recurse.
- Reports constants as `RT_FLOAT4`, so the base class always calls `SetFloat()`. `SetInt()`/`SetBool()` assert.
- `SetFloat()` repacks and marks the CB dirty.
- One binding layout per program (visibility = its stage), because VS and PS registers are numbered independently. NVRHI's root signature and validation layer accept the same registers in layouts of different visibility.

**`TextureNVRHI.*`**
- Formats with sRGB variants and depth formats are created typeless (NVRHI only creates typeless D3D12 resources when `isTypeless` is set, and depth needs it to be sampled).
- Render targets and depth-stencils use initial state RenderTarget/DepthWrite with `keepInitialState`, and clear values matching what the client clears to. Plain textures are kept in ShaderResource.
- `PF_NONE` textures create no GPU resource.
- Upload fixes: block-compressed row/slice pitch, 3D slice pitch, 24-bit → 32-bit expansion. Uploads go through `ExecuteCommands`.
- `Unbind()` really releases the resource. Each (re)creation gets a new resource id, which framebuffers use to detect stale attachments.
- `Texture::Bind()` deletes the CPU memory of dynamic render targets without nulling the pointer (a Base quirk), so the backend nulls it.
- `Enable`/`Disable` write the renderer's global slot table (previously a per-texture map that nothing consumed).

**`RenderTargetNVRHI.*`**
- `Enable()`: pushes onto the base stack, marks mipped colour buffers dirty, resets the viewport.
- `Disable()`: pops; if the stack becomes empty the back buffer becomes active (viewport reset).
- Framebuffers (linear + sRGB colour views) are created on demand and rebuilt when an attachment's resource id changes (e.g. after resize). `PF_NONE` attachments are skipped.
- `CopyColorBuffer()` is an assert stub.

**`VertexFormatNVRHI.*`**
- Input layouts are cached per vertex shader (the cache holds a reference to the shader, keeping its address unique), and the VS is passed to `createInputLayout` (needed for D3D11 later).
- Attributes sharing a semantic are grouped into one NVRHI attribute with `arraySize = n` (indices 0..n-1, same format, contiguous offsets). This works around NVRHI deriving `SemanticIndex` from the array position; non-contiguous cases assert. (The owner asked not to patch NVRHI; revisit if the assert fires.)
- Shader inputs not provided by the vertex format are added as `RGBA32_FLOAT/UINT/SINT` elements sourced from a 256-byte zero buffer in slot 1 with stride 0.
- `VAT_SHORT*` asserts.

**`VertexBufferNVRHI.*` / `IndexBufferNVRHI.*`**
- `Bind()` creates the buffer and uploads it (previously it never uploaded). `Update()` writes the whole CPU copy through `ExecuteCommands` (safe for per-frame `BU_DYNAMIC` rewrites, since NVRHI orders the copies within the command list). `Unbind()` releases. The index buffer exposes its NVRHI format.

**`RenderStateNVRHI.*`**
- `Flush()` builds a compact key (hashed) and the `nvrhi::RenderState`:
  - `BLEND_BOTH*` are expanded;
  - the same blend state and colour write mask apply to all render targets (D3D9 applies blending to all MRTs);
  - `ZB_DISABLED` turns off both the depth test and depth writes;
  - D3D9's float depth bias × 2^24 (24-bit depth) becomes D3D12's integer bias;
  - stencil is single-sided, so back = front;
  - the scissor is always enabled in the PSO, and `GetScissorRect()` returns the viewport rect when scissoring is off, or the intersection of viewport and scissor otherwise.
- Alpha test only warns once. W-buffering asserts.

**`SamplerStateNVRHI.*`**
- Per-slot conversion to `nvrhi::SamplerDesc` (anisotropy > 1 overrides the filter, as on D3D9), cached through the renderer.
- `IsMipFilterNone()` tells the renderer to restrict the SRV to mip 0, because NVRHI samplers always use `MaxLOD = FLT_MAX`.

**`ProfilerNVRHI.*`**
- Push/pop record PIX markers in the frame command list only when on the render thread during a frame. A per-thread bitmask keeps pops balanced (initially a `thread_local std::vector`, which VLD reported as leaking).
- Renamed `DisjointQuery` → `DisjointQueryNVRHI` (ODR clash with the D3D9 struct of the same name).

### Client/shader changes (D3D9-compatible)

- `Code/AppMain/GITechDemo/RenderScheme/UIPass.cpp` + `Data/shaders/UI.hlsl`: the UI projection no longer bakes in the D3D9 half-pixel offset (L/T = 0 instead of 0.5). Instead the UI vertex shader calls `PatchVSOutputPositionForHalfPixelOffset()`, which only acts when `D3D9` is defined. Approved by the owner.
- `Data/shaders/BRDFUtils.hlsli`: in `CookTorrance()`, `diffuseAlbedo / (Pi * (1 - fresnel))` is now divided by `max(..., 1e-6f)`.
  - Fully metallic materials with a colour channel of exactly 1 produce 0/0 there. D3D9 implements the division as a multiply by the reciprocal and treats `0 * INF` as 0; SM5 is IEEE, so the result is NaN.
  - The NaN (red channel of a red metallic PBR test sphere) spread through bloom and the anamorphic lens flare into large black blocks and contaminated the frame.
  - The D3D9 result is unchanged, because the numerator is 0 whenever the denominator is 0.
  - Applied without prior approval; reported to the owner.

### Issues found during testing (all fixed in this commit)

1. A debug layer break on `CREATEGRAPHICSPIPELINESTATE_RENDERTARGETVIEW_NOT_SET` → deny-listed (see above).
2. The client assert in `ShaderInput::SetTexture()` (sampler type mismatch) → FXC `/Gec` reports `sampler1D` as `Texture2D` → 1D textures created as 2D, and the declared type recovered from the preprocessed source.
3. NaN in the light accumulation buffer → BRDF 0/0 guard (see above). Diagnosed with PIX by dumping render targets per pass and scanning DDS dumps for NaN.
4. VLD leak from the `thread_local std::vector` in the profiler → replaced with a bitmask.

### Verification done

- Debug, Profile and Release x64 build cleanly. Debug runs under the harness showed no D3D12 debug layer, GPU-based validation or NVRHI validation errors.
- Profile at 2560×1440: ~1.8 ms CPU frame time; the full pass list renders (see the UI profiler).
- PIX: light accumulation after the lighting passes looks correct (shadows, IBL, PBR spheres, sky). The post-processing chain was verified to be NaN-free after the BRDF fix.
- Window resize: render targets follow the new size, with no validation errors.
- D3D9 build (`API_D3D9`) still compiles and runs. It was tested by temporarily switching `CreateInstance`, then reverted.

---

## Fix crash on close during loading, and back buffer release while in use

```
Fix NVRHI D3D12 back buffer handling on resize and shutdown

Closing the window while the app was still loading made the swap chain
resize fail, leaving no back buffers and crashing the next frame. Resizing
also released the back buffers while the last Present was still in flight.
```

Both bugs were found after moving the debug harness into the repository, running it with a close at 30 s, i.e. during loading.

### Changes

- **`RendererNVRHID3D12::ResizeBackBuffers()`**: when `IDXGISwapChain::ResizeBuffers()` fails (e.g. while the window is being destroyed), the swap chain keeps its current buffers. The back buffer handles and framebuffers are now recreated at the old size instead of being left empty, a warning is printed, and the function returns false.
- **`RendererNVRHID3D12::CreateRenderTargets()`**: bails out cleanly (clearing all back buffer arrays) if `GetBuffer()` fails.
- **`RendererNVRHI::BeginFrame()`**: returns false if there's no back buffer framebuffer. Per the `Renderer::BeginFrame()` documentation, the client skips the frame and retries later.
- **`RendererNVRHI::DrawVertexBuffer()`**: returns early (after asserting) if there is no active framebuffer. This used to crash on a null dereference in `GetBindingSet()`.
- **`RendererNVRHID3D12::ReleaseRenderTargets()`**: after NVRHI's `waitForIdle()`, also signals the frame fence on the graphics queue and waits for it.
  - `waitForIdle()` only waits for command lists submitted by NVRHI. The `Present()` that `SetDisplayResolution()` issues just before resizing isn't covered by it.
  - The debug layer flagged that as `CORRUPTION: An ID3D12Resource object ('SwapChainBuffer') is referenced by GPU operations in-flight`.
  - It happened (timing-dependent) on the resize that occurs when loading finishes and the window is maximized.

### Tooling (outside git)

- The debug harness moved from `%TEMP%\s3d_harness` to `Build/DebugHarness/` (ignored by git). `run.ps1` now resolves paths relative to its own location and writes outputs to `Build/DebugHarness/Output/`.
- The harness now resets its static state at the start of each run (`DebugHarness.cs`). Previously, a second run in the same PowerShell session exited immediately, because the "process exited" flag was still set from the first run.

### Verification done

- Debug, Profile and Release x64 build cleanly.
- Debug (validation layers): close during loading and resize mid-run both complete without D3D12/NVRHI errors.
- Profile: close during loading exits cleanly.

---

## Add NVRHI port log and debug harness tools

```
Add NVRHI port log and debug harness tools

Document the NVRHI port (context, design decisions, per-commit change
history and verification tooling) so that work can be resumed from a
fresh session, and add the debug harness used to test the backend
without an interactive debugger.
```

- Added this document (`NVRHI_PORT_LOG.md`) at the repo root.
- Moved the debug harness from `Build/DebugHarness/` (git-ignored) to `Tools/DebugHarness/`, so it is now part of the repo, and added a `README.md` with its usage.
  - Contents: `run.ps1` + `DebugHarness.cs` (run the app under the minimal debugger), `events.ps1` (PIX event list → draw IDs per marker) and `DdsScan.cs` (NaN/Inf scan of DDS render target dumps).
  - `run.ps1` resolves the repo root relative to its own location (`$PSScriptRoot\..\..`), so the move needed no script changes.
- `.gitignore`: added `/[Tt]ools/DebugHarness/[Oo]utput/` (harness logs and screenshots).
- Verified with a Profile smoke run from the new location.
- History: the messages of the two previous commits were reworded (at the owner's request) to the summaries written in their sections. Trees, authors and dates were unchanged; only the hashes changed.
- Commit messages carry no `Co-Authored-By` (or other AI attribution) trailers, at the owner's request. An intermediate version of the reworded commits had them; they were removed by rewriting the commits again, which is why the hashes changed twice.
