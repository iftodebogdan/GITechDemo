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

- **Goal:** run the unmodified GITechDemo client (`Code/AppMain/GITechDemo`, render passes and `Data/shaders`) on `API_NVRHI_D3D12`, `API_NVRHI_D3D11` and `API_NVRHI_VULKAN` (all working), with frames matching the D3D9 backend at comparable performance. D3D9 debugging tools no longer work, which is the main motivation. Long term, the client code and shaders become a teaching exercise ("reimplement the client").
- **Entry point:** `GITechDemo::Init()` in `Code/AppMain/GITechDemo/GITechDemo.cpp`. The backend is selected with the `-api <name>` command line argument (`null`, `d3d9`, `d3d9on12`, `nvrhi_d3d11`, `nvrhi_d3d12`, `nvrhi_vulkan`), default `nvrhi_d3d12`. Use `-api d3d9` to compare against the reference backend (D3D9 must keep working). With the harness, pass it as `run.ps1 -AppArgs "-api d3d9"`.
- **Where changes go:** `Code/Synesthesia3D/NVRHI/`. `Code/Synesthesia3D/Base/` (the abstract API, fully documented in its headers) only under exceptional circumstances and only if D3D9 compatibility is guaranteed. So far the only `Base/` changes made for the port are in `ResourceData.h`: enabling `ENABLE_NVRHI_D3D11` and `ENABLE_NVRHI_VULKAN`, and an `API_MAX` value at the end of `Synesthesia3D::API` (requested by the owner).
- **Do not modify `Code/Synesthesia3D/External/NVRHI`:** it is prebuilt (`External/NVRHI/bin`, `lib`) and the owner wants to stay on baseline NVRHI. Work around NVRHI limitations in the backend and `assert` where the workaround can't cover a case.
- **Client/shader changes** are kept to a minimum and must stay D3D9-compatible. They are listed explicitly in each section.
- **Priorities:** GPU profiler timings (done) > window resize polish (done) > exclusive fullscreen (done) > device removal/TDR recovery (done) > NVRHI D3D11 backend (done, including real-TDR recovery tests on D3D11 and D3D12) > NVRHI Vulkan backend (done, see "Vulkan backend plan" below) > stability pass (done: long-run, alt-tab, device removal during loading, asserts on unsupported formats and features) > review against NVIDIA's Donut framework and samples (done: "Fixes found by comparing with Donut", "Donut-style cache keys", "Compile time switch for GPU-based validation", "NVRHI idioms from Donut"). The owner prefers focused iterations over large unrelated changes at once, and **reviews every step before it is committed**: finish a step, report, and wait for the go-ahead.
- **Vulkan backend plan** (agreed with the owner; one commit per step):
  1. Vendor DXC (with SPIR-V code generation), the Khronos validation layer and SPIRV-Reflect under `External/`, so that a GitHub checkout needs no Vulkan SDK. **Done**, see "Vendor DXC, the Vulkan validation layer and SPIRV-Reflect".
  2. Shaders that DXC can compile, still D3D9-compatible. **Done**, see "Shaders compile with DXC: client texture sampling layer, real 1D textures".
     - **The engine provides no shader abstraction layer.** It compiles what it's given and only identifies the target through defines: `HLSL`, `VERTEX`/`PIXEL`, `DEBUG`, `D3D9` or `NVRHI`, plus new `NVRHI_D3D11`/`NVRHI_D3D12`/`NVRHI_VULKAN`. DXC also predefines `__spirv__`.
     - GITechDemo brings its own compatibility layer in `Data/shaders/Common.hlsli`:
       - wrapper types `Sampler1D/2D/3D/Cube`: `typedef`s of `samplerXD` under `D3D9`, otherwise `struct { TextureXD Texture; SamplerState Sampler; }`;
       - overloaded `SampleTexture()`/`SampleTextureLevel()`;
       - all `tex*D` calls and `sampler2D` helper parameters migrated to these.
     - Also:
       - the 7 holder structs with `static const` members (shared with C++) become namespaces;
       - braces around a `case` in `UI.hlsl`;
       - explicit array sizes for the RSM kernel copies.
     - The backend drops `/Gec`, matches the reflected `Name.Texture`/`Name.Sampler`, and creates real `Texture1D`s (no more W×1 2D textures, nor the `sampler1D` preprocessing hack).
  3. DXC (DXIL SM 6.0) for D3D12, through `dxcompiler.dll`. **Done**, see "D3D12 compiles shaders with DXC (DXIL)". FXC stays only for D3D11, which needs DXBC, and for the D3D9 backend (SM3). Make the reflection backend-neutral, with D3D11/D3D12 reflection sharing one walker.
  4. The SPIR-V compile path and SPIRV-Reflect reflection. **Done** (verified against the DXBC/DXIL reflection on D3D11/D3D12), see "SPIR-V compilation and reflection".
     - `-fvk-use-dx-layout`, so the SM5 repack tables stay valid;
     - PS resources in descriptor set 1, via `-auto-binding-space 1`;
     - binding slots taken from reflection, with NVRHI's Vulkan binding offsets set to 0. DXC numbers implicit bindings sequentially and ignores `-fvk-*-shift` for them. The Vulkan binding layouts themselves (sets, offsets) are part of step 5.
  5. `RendererNVRHIVulkan`, in sub-steps (borderless windowed only):
     - **5a, bring-up to a correct frame. Done**, see "NVRHI Vulkan backend: bring-up":
       - instance/device (Vulkan 1.3: timeline semaphores, dynamic rendering, scalar block layouts), swap chain with sRGB views, frame pacing, present, resize, vsync;
       - per-stage descriptor sets, vertex attributes by shader input location, a queue lock (Vulkan queues must be externally synchronized);
       - growing volatile constant buffer versions, format caps.
     - **5b, GPU timestamps. Done**, see "NVRHI Vulkan backend: GPU timings": `GPUTimestampQueriesNVRHI` with a Vulkan timestamp query pool, read back on the CPU.
     - **5c, device-lost recovery. Done**, see "NVRHI Vulkan backend: device-lost recovery": detection without NVRHI's throwing calls, recreation of the logical device, NVRHI device, swap chain and GPU resources (the instance and surface are kept). Tested with real TDRs. After a TDR, the process may crash at exit inside NVIDIA's driver DLLs; that's a driver bug, also reproduced without our code (see "Known limitations").
     - Not planned yet: a `D24S8` → `D32S8` fallback for GPUs without D24S8 (AMD). It can't be tested on this machine (NVIDIA RTX 3090), and the depth bias conversion assumes 24 bit depth.
- **D3D11 backend** (done, in three commits):
  1. A shared DXGI base class (`RendererNVRHIDXGI`), as a pure refactor.
  2. A `-api <name>` command-line switch covering every `Synesthesia3D::API` value. Keep the name ↔ enum mapping reusable: runtime backend switching may come later.
  3. The D3D11 backend itself.
  - **Real TDR testing** uses `dxcap -forcetdr`.
    - It resets every GPU application on the machine, so **ask the owner right before each run**.
    - It needs administrator rights: launch it with `Start-Process C:\Windows\System32\dxcap.exe -ArgumentList '-forcetdr' -Verb RunAs -Wait`. The owner then confirms a UAC prompt.
    - A single run hits every GPU process, so several harness instances (e.g. D3D11 Debug + D3D12 Profile) can be tested with one prompt.
  - PIX can't capture D3D11; RenderDoc is installed (`C:\Program Files\RenderDoc`).
- **Status of the D3D12 backend:** the owner compared the same frame on D3D9 and NVRHI D3D12 and found them identical. The only difference was the main menu fading out on D3D12 in that capture; the right-side title text doesn't fade, by design. GPU frame time is on par with D3D9 (see the performance notes below) and CPU frame time is lower.
- **Display modes:** the demo is expected to run mostly in borderless windowed mode, so exclusive fullscreen edge cases (alt-tab, non-primary displays) are low priority.

### Solution / build

- `Code/Solutions/GITechDemo.sln`; solution platforms are `Windows_x64` / `Windows_x86`, configurations `Debug`, `Profile`, `Release`.
  Command line: `MSBuild.exe Code\Solutions\GITechDemo.sln /m /p:Configuration=Debug /p:Platform=Windows_x64`.
- Synesthesia3D is a DLL. The API-agnostic NVRHI files are listed in `Code/Synesthesia3D/Synesthesia3D.vcxitems`. The Windows-only ones (`RendererNVRHIDXGI`, `RendererNVRHID3D11`, `RendererNVRHID3D12`, and the Windows implementation of the Vulkan platform interface, `VulkanPlatformNVRHIWin`) are in `Code/Synesthesia3D/Synesthesia3D_win.vcxproj` (+ `.filters`), like the D3D9 backend. `RendererNVRHIVulkan` and the `VulkanPlatformNVRHI` interface are platform agnostic, in the `.vcxitems`; a port to another platform (e.g. Linux) would add its own `VulkanPlatformNVRHI` implementation to its platform project. Warnings are treated as errors.
- NVRHI is only enabled on x64 (`ENABLE_NVRHI*` in `Base/ResourceData.h`).
- Third-party dependencies are vendored in `Code/Synesthesia3D/External/`, each with its license and (for the ones added during the port) a README with version and source: NVRHI (prebuilt), `DXC`, `VulkanValidation`, `SPIRV-Reflect`, RenderDoc, VLD, D3D9/D3D9On12 headers, gmtl, lz4.
  - The Synesthesia3D post-build step copies the DLLs to the output folder. All x64 configurations get `dxcompiler.dll` and `dxil.dll`; Debug x64 also gets the validation layer in `VulkanLayers/`.
  - The Vulkan loader (`vulkan-1.dll`) comes with the GPU driver. NVRHI and `RendererNVRHIVulkan` (through `VulkanPlatformNVRHIWin`) load it dynamically, so no Vulkan SDK is needed to build or run. The Vulkan headers come with NVRHI (`External/NVRHI/thirdparty/Vulkan-Headers/include`, in the include path of `Synesthesia3D_win.vcxproj`).
- Libraries linked through `#pragma comment`: NVRHI (`RendererNVRHI.cpp`), `dxgi` (`RendererNVRHIDXGI.cpp`), `d3d12` (`RendererNVRHID3D12.cpp`), `d3d11` (`RendererNVRHID3D11.cpp`), `d3dcompiler` (`ShaderCompilerNVRHI.cpp`), `dxguid` (`ShaderCompilerNVRHI.cpp`, and `RendererNVRHIDXGI.cpp` in Debug). DXC (`dxcompiler.dll`, `dxil.dll`) isn't linked: `ShaderCompilerNVRHI` loads it at runtime from the directory of the Synesthesia3D DLL.
- Run with the working directory set to `Data/`. Output goes to `Bin/x64/<Config>/GITechDemo/`.
- `Profile` = optimized build with profile markers (`ENABLE_PROFILE_MARKERS`) and no debug layers. Use it for PIX/RenderDoc captures and timings.
  `Debug` = D3D12 debug layer + GPU-based validation + NVRHI validation layer (slow: ~100 ms/frame at 1440p, ~40 s first frame; GPU-based validation can be turned off with `NVRHI_D3D12_GPU_BASED_VALIDATION` in `RendererNVRHID3D12.cpp`, see "Compile time switch for GPU-based validation"). On D3D11: D3D11 debug layer + NVRHI validation layer, with no GPU-based validation (~30 ms/frame, no first frame stall). On Vulkan: Khronos validation layer (vendored, see above) + NVRHI validation layer (~50 ms CPU frame time from the validation, no first frame stall).

### Backend architecture (Code/Synesthesia3D/NVRHI)

| File | Responsibility |
|---|---|
| `RendererNVRHI.*` | API-agnostic NVRHI renderer: frame begin/end, upload command list (`ExecuteCommands`), draw state tracking (active VS/PS, texture slots, viewport), `DrawVertexBuffer`, `Clear`, caches (pipelines, binding sets, samplers; keyed by structs with == and a hash, like Donut's), dummy resources, mip generation, internal shader compilation. |
| `RendererNVRHIDXGI.*` | Shared base of the DXGI backends (D3D11/D3D12). DXGI factory, adapter selection (high-performance GPU), swap chain (flip discard, `RGBA8_UNORM`), back buffer framebuffers (linear + sRGB views), present, resize and exclusive fullscreen (`ApplyDisplayMode()`, on the primary display), device removal detection and device recreation (`IsDeviceLost()`, `RecreateDevice()`), and device caps (primary display modes, pixel formats). The API-specific parts are hooks: device creation, back buffer handles, GPU drain, frame pacing and format support. |
| `RendererNVRHID3D12.*` | D3D12 hooks: device (highest feature level from 12_1 down to 11_0; debug layer, GPU-based validation, info queue), queues, back buffer handles, frame pacing (fence events per back buffer), GPU drain, format support, GPU timestamp queries (`GPUTimestampQueriesD3D12`). |
| `RendererNVRHID3D11.*` | D3D11 hooks: device (feature level 11_1 or 11_0; debug layer, info queue; multithread protected immediate context), back buffer handle (buffer 0 only), frame pacing (`IDXGIDevice1::SetMaximumFrameLatency(3)`), GPU drain (`ClearState()` + `Flush()`), format support, GPU timestamp queries (`GPUTimestampQueriesD3D11`). `SupportsConcurrentCommandLists()` returns false (see Threading). |
| `RendererNVRHIVulkan.*` | Vulkan backend (on `RendererNVRHI` directly, no DXGI), platform agnostic: loads the Vulkan functions it uses through the loader (X-macro lists in the implementation); instance (validation layer and debug messenger in Debug), surface, physical device (prefers discrete GPUs, needs a queue family that presents to the surface), device (Vulkan 1.3: timeline semaphores, dynamic rendering, scalar block layouts) and NVRHI device; swap chain (RGBA8 or BGRA8, mutable format for sRGB views, FIFO/IMMEDIATE/MAILBOX by vsync, recreated when vsync changes), frame pacing (waits on the graphics queue's timeline semaphore for the submission ID of the frame 3 frames back), image acquisition and presentation (semaphores attached to the frame's submission in `OnFrameSubmitting()`), resize/out-of-date recreation, format caps (`vkGetPhysicalDeviceImageFormatProperties`). GPU timestamp queries (`GPUTimestampQueriesVulkan`, a query pool read back on the CPU), device-lost detection and recovery (`IsDeviceLost()`, `RecreateDevice()`). |
| `VulkanPlatformNVRHI.h` | Interface for what Vulkan leaves to the platform, used by `RendererNVRHIVulkan`: loading the Vulkan loader, the validation layer path, the surface extension and surface creation, the window size and the display modes. `Create()` is defined by the platform's implementation. |
| `VulkanPlatformNVRHIWin.*` | Windows implementation (in `Synesthesia3D_win.vcxproj`): `vulkan-1.dll`, `VK_ADD_LAYER_PATH`, `VK_KHR_win32_surface`, `GetClientRect()`, `EnumDisplaySettings()`. |
| `ShaderCompilerNVRHI.*` | Runtime shader compilation and the matching reflection interfaces. FXC for DXBC (D3D11); DXC for DXIL (D3D12) and SPIR-V (Vulkan), from the vendored `dxcompiler.dll`, loaded at runtime; SPIR-V reflection through SPIRV-Reflect. Thread safe. |
| `ShaderProgramNVRHI.*` | Compilation through `ShaderCompilerNVRHI` (format from `RendererNVRHI::GetShaderBytecodeFormat()`), shader reflection (one walker for the D3D11 and D3D12 reflection interfaces, a SPIRV-Reflect based one for SPIR-V, and a development check comparing them, `S3D_NVRHI_CHECK_SPIRV_REFLECTION`), SM3→SM5 constant repacking, per-stage binding layouts, volatile constant buffers (sizes rounded up to 256 bytes). Keeps the bytecode, so its GPU objects can be recreated without recompiling (`CreateDeviceObjects()`/`ReleaseDeviceObjects()`). |
| `TextureNVRHI.*` | Texture creation/upload, typeless resources for sRGB/depth views, mip-dirty tracking for render targets, cached mip generation framebuffers/binding sets. |
| `RenderTargetNVRHI.*` | Render target stack integration; framebuffers created lazily, linear + sRGB variants, rebuilt when the attachments' GPU resources change. |
| `VertexFormatNVRHI.*` | Input layouts per (vertex format, vertex shader), with dummy elements for shader inputs not provided by the vertex format. |
| `VertexBufferNVRHI.*`, `IndexBufferNVRHI.*` | GPU buffers, uploaded from the CPU copy (owned by the base `Buffer`) on `Update()`. |
| `RenderStateNVRHI.*` | Converts base render state into `nvrhi::RenderState`, plus a compact key of it for the pipeline cache (`RenderStateKey`); scissor rectangle. |
| `SamplerStateNVRHI.*` | Converts per-slot sampler state into cached `nvrhi::ISampler`s. |
| `ProfilerNVRHI.*` | PIX markers (`beginMarker`/`endMarker`) and GPU timings through the API-specific `GPUTimestampQueriesNVRHI` interface (declared in `RendererNVRHI.h`). |
| `MappingsNVRHI.*` | Format/enum mapping tables, sRGB format variants. |

Key design points (details in the history sections):
- **Shaders:** compiled at runtime by `ShaderCompilerNVRHI`, concurrently on the resource loading threads.
  - D3D11 uses FXC: `vs_5_0`/`ps_5_0` DXBC.
  - D3D12 uses DXC: `vs_6_0`/`ps_6_0` DXIL, signed by `dxil.dll`. Device creation fails if Shader Model 6.0 isn't supported.
  - Vulkan uses DXC's SPIR-V output: Vulkan 1.2, D3D constant buffer packing (`-fvk-use-dx-layout`), descriptor set 0 for vertex shaders and 1 for pixel shaders.
  - Debug/Profile builds embed debug information for PIX/RenderDoc (DXC `-Zi -Qembed_debug`, FXC `D3DCOMPILE_DEBUG`). For SPIR-V, `-Zi` emits `OpSource`/`OpLine`.
  - The engine has no shader abstraction layer. Shaders must use SM4+ syntax on NVRHI, and can identify their target through the defines `HLSL`, `VERTEX`/`PIXEL`, `DEBUG` (Debug/Profile), `NVRHI` and `NVRHI_D3D11`/`NVRHI_D3D12`/`NVRHI_VULKAN` (`RendererNVRHI::GetShaderTargetDefine()`).
  - **`D3D9` must not be defined**: the D3D9 backend defines it, and shaders use it to select D3D9 code such as the half-pixel offset fix-up.
  - GITechDemo's shaders work on every backend through the client's own texture sampling layer in `Data/shaders/Common.hlsli`: `Sampler2D` etc. and `SampleTexture()`/`SampleTextureLevel()`. They compile with FXC SM3/SM5 and DXC DXIL/SPIR-V (`Tools/ShaderCheck/check.ps1`).
- **Constants:** each `cbuffer XResourceTable { XConstantTable XParams; }` variable is reported to the base API as one `IT_STRUCT`/`RT_FLOAT4` constant sized like the SM3 register image (every scalar/vector/matrix column = one 16 byte register, which is the layout the client's C++ structs use). `SetFloat()` repacks it into the SM5 layout using a table built from reflection, converting float→int/uint/bool where the HLSL type requires it. The register index of such a constant is an opaque handle (index in the program's reflection table).
- **Samplers:** the base API binds a texture together with its sampler state (D3D9 style).
  - The backend pairs a texture named `Name.Texture` (`t#`) with a sampler named `Name.Sampler` (`s#`). That's how the compilers name the members of a global `struct { Texture2D Texture; SamplerState Sampler; } Name;`.
  - The pair is reported as one `IT_SAMPLER*` constant `Name`, whose register index is the sampler's index (`Sampler::nSamplerIndex`, used by `Texture::Enable()` and `SamplerState`). The binding slots of the texture and sampler (`nTextureSlot`, `nSamplerSlot`) are tracked separately.
    - On D3D, the index is `s#` and the slots are `t#`/`s#`.
    - In SPIR-V, binding numbers are shared by all resources of a stage and can exceed 16, so the index is the sampler's position in binding order.
  - Unpaired textures or samplers assert.
  - 1D textures are real `Texture1D`s.
- **Draw:** state is resolved at `DrawVertexBuffer()` time: input layout (VF + VS) → binding sets per stage (VS layout, PS layout) → pipeline (keyed on shaders, input layout, binding layouts, framebuffer formats, render state) → `GraphicsState` → draw.
- **GPU timings:** native timestamp queries (NVRHI timer queries only give durations, but the UI also needs start/end times). Same units as D3D9: start/end in µs relative to the first timestamp, duration in ms. Results become available a few frames later (a ring of 4 frame slots × 512 timestamps). D3D11 brackets each frame slot with a `TIMESTAMP_DISJOINT` query (`GPUTimestampQueriesNVRHI::BeginFrame()`), which provides that frame's frequency; frames reported as disjoint are discarded. Vulkan resets the frame slot's queries in `BeginFrame()`, and reads the results with `vkGetQueryPoolResults()` instead of resolving them on the GPU.
- **Threading:** resources are loaded on all worker threads (as with D3D9). Uploads from non-render threads go through a mutex-protected upload command list (`ExecuteCommands`); NVRHI's D3D12 descriptor heaps are internally synchronized. Everything else (caches, draw state) is only touched by the render thread.
  - The upload mutex (`m_tUploadMutex`) also covers every `runGarbageCollection()` and the frame command list's `open()`: NVRHI doesn't synchronize its lists of in-flight command lists (D3D12, Vulkan) or its Vulkan command buffer pool between submissions, garbage collection and `open()` (see "Fixes found by comparing with Donut").
  - On D3D12 and Vulkan, the upload command list is not an "immediate" one: NVRHI allows only one immediate command list to be open at a time, and uploads can be recorded while the frame's is open.
  - In-frame uploads (render thread, frame command list) request the resource's usage state again after the write (`setBufferState()`/`setTextureState()`), because `setGraphicsState()` only transitions bindings that changed.
  - **D3D11:** all NVRHI command lists are the same immediate context, and only one may be open at a time. So the render thread holds the upload mutex from `BeginFrame()` to `EndFrame()` (`RendererNVRHI::SupportsConcurrentCommandLists()`), and worker thread uploads are recorded between frames.
  - The D3D11 immediate context is also multithread protected (`ID3D11Multithread`), because the render thread uses it outside of frames (Present, query results, GPU drains).
  - **Vulkan:** queues must be externally synchronized, so `m_tUploadMutex` also serializes everything that uses the queue: `executeCommandList()` (already the case for uploads and the frame), presentation, and `WaitForGPUIdle()` (`vkDeviceWaitIdle()`). Command lists are recorded concurrently, like on D3D12.
- **Vulkan specifics** (details in "NVRHI Vulkan backend: bring-up"):
  - **Bindings:** each stage's resources are in their own descriptor set (VS 0, PS 1), via `BindingLayoutDesc::setRegisterSpaceAndDescriptorSet()` (only on Vulkan: on D3D12 the register space must stay 0). The slots are the SPIR-V binding numbers, so NVRHI's per-type Vulkan binding offsets are 0.
  - **Vertex inputs** are matched by location: `VertexFormatNVRHI::CreateInputLayoutByLocation()` builds one attribute per shader input in location order (NVRHI assigns the locations in attribute order).
  - **Volatile constant buffers** have a fixed number of versions on Vulkan (one per write, reused once the GPU has finished the frame), so `RendererNVRHI::WriteConstantBuffer()` grows a buffer when a frame writes it more often than its versions can cover (`GetMaxFramesInFlight()`).
- **Device removal (TDR):** D3D11/D3D12/Vulkan devices can't be reset like D3D9 devices. When the device is removed or lost, `BeginFrame()` recreates the native/NVRHI device (shared DXGI code on D3D; on Vulkan the logical device, keeping the instance and surface), the swap chain and the GPU objects of every resource from their CPU copies; the client doesn't notice. If recreation fails, frames are skipped and it's retried on the next frame. On Vulkan, NVRHI throws `vk::DeviceLostError` from some calls on a lost device, so the backend avoids them (see "NVRHI Vulkan backend: device-lost recovery").

### Verification tooling

- **Debug harness** in `Tools/DebugHarness/` (part of the repo; usage in its `README.md`). Its `Output/` folder is git-ignored. It's a Win32 debug-API "debugger" written in C# (`DebugHarness.cs`), driven by `run.ps1`:
  `Tools\DebugHarness\run.ps1 -Config Debug -ShotSeconds 60 -CloseSeconds 75 [-ResizeSeconds 50] [-MinimizeSeconds 30] [-TimeoutSeconds 30] [-Tag name] [-AppArgs "-api nvrhi_d3d11"]`
  - Logs `OutputDebugString` output (D3D11/D3D12/DXGI debug layers, NVRHI validation, `S3D_DBGPRINT`) to `Tools/DebugHarness/Output/log_<Tag>.txt`.
  - Logs window size changes. The client shows/maximizes its window once loading is done, which makes it a rough load time indicator.
  - Logs display mode changes of the primary display (e.g. exclusive fullscreen mode switches).
  - If the app doesn't exit within `TimeoutSeconds` after being closed, logs the main thread's call stack and terminates it.
  - Note: `PrintWindow` blocks while the app's main thread is busy (e.g. the first Debug frames, where GPU-based validation makes pipeline creation take ~40 s), which delays the following harness actions.
  - The app is started with `_NO_DEBUG_HEAP=1`.
    - Processes started under a debugger otherwise use the Windows debug heap, which serializes allocations across threads. Concurrent DXC compilations were ~30× slower with it: 4.6 s instead of 0.2 s for all shaders.
    - Visual Studio disables the debug heap by default too.
    - Use the same variable when timing a run under a custom debugger.
  - Window size changes are sometimes logged out of order (with a later timestamp). Use the earliest `window` line as the load time.
  - Continues past debug-layer breaks (exception `0x87A`) and breakpoints.
  - Logs and dismisses CRT assert dialogs.
  - Logs symbolized call stacks and the faulting module on exceptions.
  - Logs the first 20 first-chance C++ exceptions (`0xE06D7363`) with their call stacks, and passes them on to the app. DXC throws and catches a few internally while compiling (e.g. the internal shaders at startup); those are expected.
  - Can resize the window, take a screenshot and close the app.
    - Screenshots: `Output/shot_<Tag>.png` uses `PrintWindow` with `PW_RENDERFULLCONTENT`. It works for the NVRHI flip-model swap chains (D3D11 and D3D12) only; D3D9 windows come out blank.
    - `Output/shot_<Tag>_screen.png` is a GDI screen grab (`CopyFromScreen`), see below.
- **Shader compile check:** `Tools\ShaderCheck\check.ps1 [-Targets d3d9,nvrhi_d3d11,nvrhi_d3d12,nvrhi_vulkan] [-Filter "*.hlsl"] [-DebugDefine] [-AsmDir <dir>]`.
  - It compiles every entry point (`vsmain`/`psmain` of each `Data/shaders/*.hlsl`) with each backend's compiler and defines: FXC SM3 for D3D9, FXC SM5 for D3D11, DXC DXIL for D3D12, DXC SPIR-V for Vulkan. FXC comes from the Windows SDK; DXC is the vendored one.
  - It reports errors and warnings; the exit code is the number of failures.
  - `-AsmDir` writes the disassembly, e.g. to diff a shader refactoring before/after (D3D9's SM3 output is the most useful to diff, since its register layout is stable).
  - Separately, the GITechDemo project compiles all shaders for SM3 at build time (custom build steps in `Code/AppMain/GITechDemo.vcxitems`, with the DirectX SDK's `fxc.exe` from `External/D3D9`). So D3D9 compile errors also break the build.
- **RenderDoc** is installed (`C:\Program Files\RenderDoc`, `renderdoccmd.exe`). PIX can't capture D3D11, so use RenderDoc for D3D11; it also works for D3D12. Not used yet.
- **PIX** (D3D12 only; installed: `C:\Program Files\Microsoft PIX\2603.25\pixtool.exe`). Workflow:
  - Capture: `pixtool launch <exe> --working-directory=<repo>\Data take-capture --open save-capture cap.wpix save-event-list events.csv`.
    The capture is taken as soon as the first frames are presented (~10 s after launch in Profile), i.e. before temporal effects (auto exposure, autofocus) have converged.
  - Find draws: `Tools\DebugHarness\events.ps1 -Csv events.csv -Marker "<pass name>"` lists the draws under a profile marker, with their global IDs.
  - Dump render targets: `pixtool open-capture cap.wpix save-resource out.png --global-id=<ID> [--rtv=N]`. Use `.dds` for raw float data. The `--marker` option is rejected by this PIX version.
  - Scan for NaN/Inf: `Add-Type -Path Tools\DebugHarness\DdsScan.cs; [DdsScan]::Scan("rt.dds", <channels>)` (16 bit float DDS).
- **GDI screen grabs** (`CopyFromScreen`, the harness's `_screen.png`):
  - At the machine's console session they only show the desktop wallpaper, so D3D9 reference images can't be captured automatically there.
  - Over Remote Desktop (the owner sometimes works that way; check with `query session`), they do capture the window contents, including D3D9.
  - Final visual comparisons against D3D9 are still done by the owner.

### Known limitations / TODO

- Exclusive fullscreen mode always uses the primary display (like D3D9's `D3DADAPTER_DEFAULT`). The window offset passed to `SetDisplayResolution()` is ignored: flip model swap chains always present to the whole window, whereas D3D9 could present to a sub-rectangle.
- Fullscreen focus loss/restore has been tested by minimizing/restoring the window and with a real Alt+Tab (D3D12 and D3D11, see "Long-run stability and alt-tab tests"). Not tested: a non-primary display, and refresh rates other than ~60 Hz.
- Vulkan GPU timestamps don't handle the wrap-around on devices with fewer than 64 valid timestamp bits (`timestampValidBits`; NVIDIA has 64). A marker spanning a wrap reads as 0 ms.
- **Vulkan:**
  - **After a device loss (TDR), the process often crashes at exit** with an access violation inside the NVIDIA driver's DLL unload code (`nvgpucomp64.dll`, `nvapi64_impl.dll`, `nvppex.dll`, sometimes another DLL). It's an NVIDIA driver bug (drivers 610.88 and 621.47, RTX 3090; rarer with 621.47, which has other TDR crashes of its own, see "NVRHI Vulkan backend: device-lost recovery"):
    - A minimal standalone Vulkan program (window, swap chain, acquire/submit/present loop, then a by-the-book teardown) crashes the same way after a TDR. It even crashes when it skips the teardown completely. Without a swap chain it exits cleanly.
    - So no teardown order in the application avoids it (keeping the instance and the driver loaded until exit didn't help either: 4 of 7 runs still crashed). D3D12 isn't affected.
    - Rendering itself recovers correctly; only the exit fails. Only skipping DLL unloading (e.g. `TerminateProcess()`) would avoid it, which is the application's decision, not the renderer's.
    - Details in "NVRHI Vulkan backend: device-lost recovery".
  - Exclusive fullscreen mode isn't supported: fullscreen requests stay windowed, with a warning.
  - No `D24S8` fallback: devices without `D24_UNORM_S8_UINT` (AMD) aren't handled (see the Vulkan plan in "Goal and constraints").
  - It reports fewer supported pixel format/usage/texture type combinations than DXGI (290 vs 314): no `B5G6R5`/`B5G5R5A1` render targets (NVIDIA driver), and no `PF_X8R8G8B8` at all (Vulkan has no X8 formats). Programmatically created textures fall back to another format; a texture file with an unsupported format asserts (see "Assert on unsupported texture formats and features"). X8 can optionally be emulated with `NVRHI_VULKAN_EMULATE_X8_FORMATS` (`RendererNVRHIVulkan.h`, off by default).
  - The harness's PrintWindow screenshots work for Vulkan windows too (tested over Remote Desktop). At the console, a Vulkan window covering the whole display (2560×1440) captures as black, with PrintWindow and the GDI screen grab alike: probably presented directly to the display, bypassing the compositor. Seen in Release builds; Debug builds captured correctly. Resize the window first (`-ResizeSeconds`).
  - VLD reports 5 leaks in Debug, all OS COM allocations (`ole32.dll`, `combase.dll`), like the D3D ones.
- **D3D11:** exclusive fullscreen comes from the shared DXGI code. Entering it and the Alt+Tab round trip have been tested on D3D11; leaving it and display mode changes (e.g. 1920×1080) only on D3D12. Device removal recovery has been tested on D3D11 and D3D12 with real TDRs (`dxcap -forcetdr`).
- **D3D11 frame pacing** uses `SetMaximumFrameLatency()`, so Present blocks when too many frames are queued. It doesn't use a frame latency waitable object, because DXGI refuses exclusive fullscreen for swap chains created with `DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT`.
- GPU timings are affected by other applications using the GPU. When measuring, check that no other 3D application is running, e.g. with the `\GPU Engine(*engtype_3D)\Utilization Percentage` performance counters (`Get-Counter`). A background application caused periodic 2× GPU frame time spikes; see the GPU frame time spikes section in the history below.
- `RenderTargetNVRHI::CopyColorBuffer()` isn't supported: it prints an error and asserts (unused by the client). D3D9's version is a synchronous readback that can be called mid-frame; matching that isn't worth it (see "Assert on unsupported texture formats and features"). For a CPU copy of a render target, copy it to a staging texture and read that back.
- Alpha test (`RenderState::SetAlphaTestEnabled(true)`) isn't supported: drawing with it enabled prints an error and asserts, instead of silently ignoring it. The client uses `clip()` instead.
- `VAT_SHORT2/4` vertex attributes assert (D3D9 expands them to float; there's no DXGI equivalent).
- The vendored NVRHI is header version 21. Upstream (version 25 in Donut, 29 on `main` as of 2026-11) has fixes that matter to this backend: barriers for unchanged bindings after in-frame writes, locking of Vulkan submissions and garbage collection, and no rebinding of Vulkan descriptor sets on every draw. The first two are handled in the backend (see "Fixes found by comparing with Donut"); the last one is only a CPU cost. The owner decided to stay on the vendored version for now; an update would need `synchronization2` enabled on Vulkan (newer versions always use `vkCmdPipelineBarrier2`).
- NVRHI derives D3D12 semantic indices from attribute array positions; non-contiguous semantic indices assert (see `VertexFormatNVRHI.cpp`).
- Visual parity with D3D9: confirmed by the owner on a side-by-side capture of the same frame (see "Status" above). Both backends are equally dark in the shadows. That's exposure/colour grading tuning, to be revisited later, not a port issue.
- Device removal is detected and handled at frame boundaries, on the render thread. A removal while worker threads are loading resources is survived: resource creation failures are tolerated, uploads are skipped, and the first frame after loading recreates everything. A GPU reset during device creation at startup is retried (see "Survive a device removal during resource loading and startup"). Remaining gaps:
  - A removal **during** an upload copy on another worker thread can still crash inside NVRHI: the copy writes into upload memory that `ID3D12Device5::RemoveDevice()` unmaps (3 of 6 simulated runs at N = 80 and 150). Not seen with real TDRs (16 runs).
  - The NVIDIA D3D12 driver can crash inside its own calls while the GPU is being reset (seen once, in `ID3D12GraphicsCommandList::Close()` during loading).
  - Tested on D3D12 (simulated and real removals); D3D11 shares the code paths (its startup retry was tested). Vulkan wasn't tested during loading.
- After a device recreation, all pipelines and binding sets are rebuilt on the next frame. In Debug, GPU-based validation makes that frame take ~40 s, the same as the first frame after startup. Profile/Release recover in a fraction of a second.
- On exit, Visual Leak Detector (Debug builds) reports a few leaks, typically 1–5, that are allocations inside the D3D12 runtime:
  - `D3D12SDKLayers.dll` under `DrawVertexBuffer()`, ~9 KB each, at least one per device created;
  - `D3D12Core.dll` under the adapter probing in `SelectAdapter()`;
  - `ole32.dll`.

  On D3D11, it reports 3 `ole32.dll` allocations inside `D3D11CreateDevice()` (adapter probing and device creation). The count varies from run to run. VLD then hits a first-chance access violation inside `vld_x64.dll` itself.

  Since D3D12 uses DXC:
  - D3D12 Debug runs hit the same access violation on exit, before VLD prints its leak count.
  - VLD logs a few "New allocation at already allocated address" messages while the first frames create their pipelines. That's the D3D12 runtime processing DXIL; pausing VLD around pipeline creation didn't help.
  - DXC itself is excluded from leak detection, see "D3D12 compiles shaders with DXC (DXIL)".

  None of this is in our code, and the process exits normally. D3D9 runs reported no leaks at the console session. Over Remote Desktop they report 6 `ole32.dll` allocations under `LoadLibraryExW()`, the same with and without the shader changes of "Shaders compile with DXC: client texture sampling layer, real 1D textures".

### Performance notes (for later; no optimization work planned yet)

- 1440p, Profile, same frame, GPU: D3D9 4.71 ms vs NVRHI D3D12 4.79 ms. CPU: D3D9 4.9 ms vs NVRHI 2.1 ms.
- 1440p, Profile, harness screenshots taken ~35 s after launch. That's nearly the same frame, since the camera follows a timed path. GPU: NVRHI D3D11 4.37 ms vs NVRHI D3D12 4.70 ms. CPU: 2.0 ms vs 2.2 ms.
- Per-pass GPU differences that stand out:
  - **Indirect Light was slower on NVRHI D3D12: ~1.00 ms vs 0.68 ms on D3D9.** It's the first pass to look at once profiling/optimization starts.
    - In the later D3D11/D3D12 comparison it measured 0.64 ms (D3D11) and 0.68 ms (D3D12), so re-measure on the original frame first.
    - The difference may have come from the view, or from the constant buffer sizes, which have since been rounded up to 256 bytes. Candidates to check in PIX: texture formats and sampling of the RSM inputs, sampler state (filtering, mips), and constant buffer layout/size of the repacked SM3 constants.
  - Shadow Map for Directional Light is faster on NVRHI (0.21 vs 1.02 ms on D3D9).
- **D3D12 with DXC vs FXC shaders** (same frame, Profile, 1440p): the per-pass GPU times are within ~2% (SSR 2.10 vs 2.14 ms, SSAO, Depth of Field, Directional Light Volume), **except Indirect Light: 1.01 ms with DXC vs 0.83 ms with FXC**.
  - The RSM shaders read the kernel straight from the constant buffer (no local array copy in the DXIL).
  - The code generation is the same with and without `-Zi`.
  - So it's down to DXC's code generation vs FXC's, to be looked at with the other Indirect Light notes above.
- **Load time** (harness, Profile, until the window is shown): D3D12 3.7 s with DXC, D3D11 2.7 s with FXC. Debug D3D12: 2.3 s. Under the Windows debug heap, concurrent DXC compilations were ~30× slower, see "Verification tooling".
- **Vulkan vs D3D12 CPU frame time** (Profile, 1440p, static camera, same frame): Vulkan 1.7 ms vs D3D12 2.4 ms (averages from the profiler overlay).
- **Vulkan vs D3D12 GPU frame time** (Profile, 1440p, animated camera, screenshot after 25 s, so similar but not identical frames): Vulkan 5.98 ms vs D3D12 6.18 ms on average. The passes match closely, e.g. Screen Space Reflection 1.77 vs 1.93 ms, Indirect Light 0.80 vs 0.99 ms, Depth of Field 0.58 vs 0.58 ms.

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
- **Half-pixel offset:** handled in HLSL by `PatchVSOutputPositionForHalfPixelOffset()` (`Data/shaders/Utils.hlsli`), active only when `D3D9` is defined (`ShaderProgramD3D9` defines it; `ShaderProgramNVRHI` doesn't; the `#define D3D9` in `Common.hlsli` is for IntelliSense only).
  - At the baseline, the UI was the exception: it baked the offset into its C++ projection matrix.
  - This commit moved it into the shader like the other passes (see "Client/shader changes" below).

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
- Caches use 64-bit FNV hashes plus full key vectors (protection against collisions). (Later: the sampler cache and the render state part of the pipeline key were only hashed; all caches use typed keys now, see "Donut-style cache keys".) Keys contain NVRHI object pointers, which is safe because the cached objects hold references to those objects (so their addresses can't be reused).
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

---

## GPU profiler timings, multi-threaded loading, D3D12 adapter selection

```
Add GPU profiler timings and multi-threaded loading to the NVRHI backend

Measure GPU timings with native D3D12 timestamp queries, so that the
profiler UI shows per-pass GPU times, the GPU frame time graph and the
pass timeline, like on D3D9.

Load resources on all threads with NVRHI, and drop the UnbindAll/BindAll
workaround after loading. It was hiding a full-screen triangle index
buffer that was never uploaded.

Also select the high-performance adapter and the highest supported
feature level, and resolve the remaining device creation TODOs.
```

### GPU profiler timings

- **Why native timestamps:**
  - The UI (`RenderScheme/UIPass.cpp`) uses each marker's duration, and also its start/end. The GPU frame time history is keyed on the root marker's start, and the pass timeline only shows passes whose [start, end] lies within the root's.
  - NVRHI's `ITimerQuery` only exposes durations.
  - The native D3D12 command list is available through `ICommandList::getNativeObject(nvrhi::ObjectTypes::D3D12_GraphicsCommandList)` (the validation wrapper forwards it). `EndQuery()` and `ResolveQueryData()` don't interfere with NVRHI's state cache or resource state tracking, so no `clearState()` is needed.
- **`GPUTimestampQueriesNVRHI`** (new interface in `RendererNVRHI.h`):
  - API-agnostic access to timestamp queries, organized as a ring of frame slots with a fixed number of timestamps per slot: write a timestamp, resolve a slot, signal/poll frame completion, read the resolved ticks and the frequency.
  - `RendererNVRHI::GetGPUTimestampQueries()` returns `nullptr` by default (GPU timings disabled). D3D11/Vulkan can implement it later.
- **`GPUTimestampQueriesD3D12`** (`RendererNVRHID3D12.cpp`):
  - A `D3D12_QUERY_HEAP_TYPE_TIMESTAMP` heap (4 frame slots × 512 timestamps).
  - A committed readback buffer, persistently mapped.
  - A dedicated fence signalled with the frame index after each frame's submission; frequency from `ID3D12CommandQueue::GetTimestampFrequency()`.
  - There are more frame slots than back buffers, so that, given the frame pacing, a slot's results are always available before it's reused.
  - Created at the end of `CreateDevice()` (if anything fails, GPU timings are disabled with a warning). Destroyed in `DestroyDeviceAndSwapchain()` once the GPU is idle.
- **`ProfilerNVRHI`** follows the structure of `ProfilerD3D9`:
  - `IssueDisjointQueryBegin()` (from `BeginFrame()`) selects the frame slot. If the slot's previous results are still pending, it polls them; if they're still unavailable, it discards them.
  - `PushProfileMarker(label, true)` on the render thread during a frame reserves two timestamps, writes the begin one and adds an ISSUED `GPUProfileMarkerResultNVRHI` to the base result list.
  - `PopProfileMarker()` writes the end timestamp, but only if the marker was pushed in the same frame and the results weren't released in between (checked with a generation counter).
  - Per-nesting-level state is kept in fixed-size `thread_local` arrays (no heap allocation, see the VLD issue in "Implement NVRHI D3D12 backend (first pass)").
  - `IssueDisjointQueryEnd()` (from `EndFrame()`, before closing the command list) resolves the timestamps used in the frame.
  - New `OnFrameSubmitted()` (called from `RendererNVRHI::EndFrame()` after `executeCommandList()`) signals the fence and polls the completed frames.
  - Converting a completed frame's results:
    - same units as D3D9: start/end in µs relative to the first timestamp read, duration in ms (values below 0.0001 ms clamped to 0);
    - results whose end timestamp was never written are deleted;
    - `Profiler::UpdateGPUProfileMarkerResults()` then keeps only the newest valid result per label.
  - All result list accesses happen under the base `m_tProfileMarkerMutex` (the UI reads the results).
  - Removed the empty `DisjointQueryNVRHI` placeholder: D3D12 timestamps can't be disjoint.

### Multi-threaded resource loading (client change)

- Removed `if (GetAPI() == API_NVRHI_D3D12 && thId != 0) return;` and its `// TODO: fix multi-threaded resource loading` from `GITechDemo::LoadResources()`.
- Why it's safe now:
  - Uploads from non-render threads go through `RendererNVRHI::ExecuteCommands()`: a single upload command list, recorded, executed and garbage collected under a mutex, so only one immediate command list is open at a time (NVRHI validation requires that). (Later correction: that only held because GITechDemo renders no frames while it loads. The frame's command list is immediate too, see "Fixes found by comparing with Donut".)
  - NVRHI's D3D12 descriptor heaps lock internally (`d3d12-descriptor-heap.cpp`). The validation layer's device wrapper has no shared mutable state other than an atomic counter.
  - D3D12 resource creation and FXC compilation are thread-safe. The texture resource id counter is atomic.
  - Backend caches (pipelines, binding sets, samplers, input layouts) and draw state are only used on the render thread.
- The restriction most likely dates from the original skeleton, which recorded uploads into the frame command list opened in `Initialize()`.
- Verified with several Profile and Debug (validation layer) runs: no races, asserts or validation errors. Loading got much faster: the window, which the client shows once loading is done, now appears after ~3.5–5 s instead of ~12.7 s.

### UnbindAll()/BindAll() after loading removed (client changes)

- Removed `ResourceManager::UnbindAll()` + `BindAll()` and the `// TODO: this looks silly, but some resources aren't bound on creation` comment from the end of `GITechDemo::LoadResources()`.
  - It was added in upstream commit 4a4ea3b ("Added partial implementation for NVRHI render targets"), because `RenderTargetNVRHI::Bind()` built the framebuffer but nothing called it at creation. Framebuffers are now created lazily.
  - It also made every texture upload twice.
- **Real bug that it was hiding:** `PostProcessingPass::AllocateResources()` filled the full-screen triangle's index buffer with `SetIndices()` *after* creating it, without `Lock()`/`Update()`/`Unlock()`.
  - The GPU copy therefore stayed zero (all indices 0, i.e. degenerate triangles), and every full-screen pass drew nothing: the frame was black except for the UI, and those passes measured ~0 ms on the GPU.
  - The re-upload in `BindAll()` used to mask it, on D3D9 as well.
  - Fixed by wrapping `SetIndices()` in `Lock(BL_WRITE_ONLY)` / `Update()` / `Unlock()`, like `SkyPass` does (`Code/AppMain/GITechDemo/RenderScheme/PostProcessingPass.cpp`).
  - I checked the other client resources filled from the CPU (sky cube, UI buffers, font texture); they all upload correctly.
- D3D9 was run under the harness with these changes (temporarily switching `CreateInstance` to `API_D3D9`): no asserts, errors or crashes. The visual check is up to the owner.

### D3D12 device creation (`RendererNVRHID3D12.cpp`)

- **Adapter selection** (new `SelectAdapter()`, replacing "TODO: enumerate adapters and determine index?"):
  - Adapters are enumerated with `IDXGIFactory6::EnumAdapterByGpuPreference(DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE)`. On older DXGI the fallback is `EnumAdapters1`, sorted by dedicated video memory.
  - Software adapters are skipped. The first adapter supporting D3D12 at feature level 11_0 is used, and its name and memory are printed to the debug output.
  - `RendererNVRHID3D12.h` now includes `dxgi1_6.h`.
- **Feature level** (replacing "TODO: check feature level support"):
  - Tries 12_1, 12_0, 11_1 and 11_0, in that order, instead of requiring 12_1, and prints the one obtained.
  - SM5.0 DXBC only needs 11_0.
- **`enableHeapDirectlyIndexed`**: the TODO ("is this required?") is replaced with an explanation. It isn't required: `ResourceDescriptorHeap[]` needs SM6.6, and the shaders are SM5.0.
- **`DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH`**: the TODO is kept but tagged `(exclusive fullscreen)`. That work was deferred to the next iteration at the owner's request, together with the three exclusive fullscreen TODOs in `RendererNVRHI.cpp`.

### Debug harness (`Tools/DebugHarness`)

- Logs window size changes (a rough "loading done" indicator, see above).
- New `-TimeoutSeconds` parameter (default 30): if the app doesn't exit in time after being closed, the harness logs the main thread's call stack (the thread is now suspended while its context is read) before terminating it.
- Investigated an apparent hang on close right after loading. The app's main thread was simply busy with the first Debug frame (GPU-based validation makes pipeline creation take ~40 s), and the harness's `PrintWindow` call blocked until then. With a longer timeout, the app exits cleanly.

### Verification done

- Debug, Profile and Release x64 build cleanly.
- Profile, 2560×1440:
  - ~5 ms GPU frame (Lighting ~3.5 ms, of which SSR ~1.2 ms; Post-Processing ~0.8 ms) against ~2 ms CPU.
  - The top-level pass times add up to the frame time (5.034 vs 5.033 ms), and the frame time graph and pass timeline display correctly.
  - Not cross-checked against PIX's own GPU timings.
- Debug, with validation layers: multi-threaded loading, resize mid-run, and close shortly after loading all complete without D3D12/NVRHI errors. Only the known VLD noise appears at exit.
- The debug output reports `NVIDIA GeForce RTX 3090` and feature level 12_1 on the dev machine.

---

## Exclusive fullscreen mode

```
Add exclusive fullscreen mode to the NVRHI D3D12 backend

Switch to exclusive fullscreen mode with the display mode selected in the
UI, restore it after the application regains focus, and restore the
desktop and window when going back to windowed mode, like on D3D9.

Only report the primary display's modes, which is where fullscreen mode
is used, and move the port log next to the NVRHI backend.
```

### Behaviour (matching the D3D9 backend)

- `SetDisplayResolution()` (`RendererNVRHI.cpp`):
  - **Fullscreen:** the requested size and refresh rate are snapped to a supported mode with `Renderer::ValidateDisplayResolution()`, like `RendererD3D9::ValidatePresentParameters()` does.
  - **Windowed:** the refresh rate is 0.
  - The requested mode is stored (`m_bFullscreen`, `m_nRefreshRate`, `m_vFullscreenSize`) and then applied through the new `ChangeDisplayMode()`. That calls the API-specific `ApplyDisplayMode()`, and recreates the back-buffer-sized render targets if the size changed.
- `IsFullscreen()` and `GetDisplayRefreshRate()` return the requested mode, like D3D9, even while fullscreen mode is temporarily lost.
- **Focus loss:**
  - DXGI leaves exclusive fullscreen mode when the application loses focus (e.g. alt-tab), similar to a lost D3D9 device.
  - `BeginFrame()` then skips frames (returns false, see `Renderer::BeginFrame()`) until the window is in the foreground again (`CanEnterFullscreen()`), and then restores the fullscreen mode (`IsFullscreenLost()` + `ChangeDisplayMode()`).
  - If entering fullscreen fails (e.g. `DXGI_ERROR_NOT_CURRENTLY_AVAILABLE`), the same mechanism retries later.
- The window offset parameter is ignored: flip model swap chains can't present to a sub-rectangle of the window.

### D3D12 / DXGI implementation (`RendererNVRHID3D12.cpp`)

- **`ApplyDisplayMode()`** (replaces `ResizeBackBuffers()`):
  1. Releases the back buffers (with the full GPU drain from "Fix crash on close during loading, and back buffer release while in use").
  2. Fullscreen: finds the closest display mode on the primary output (`FindClosestMatchingMode()`, e.g. 60 Hz → 59.951 Hz), enters fullscreen mode (`SetFullscreenState(TRUE)`), switches the display mode (`ResizeTarget()`), then resizes the back buffers. Windowed: leaves fullscreen mode first.
  3. Recreates the back buffer handles and framebuffers.
  - Order matters: calling `ResizeTarget()` before `SetFullscreenState()` (as some samples do) also resizes the window while it's still windowed. DXGI then restores that size when leaving fullscreen mode, so the window came back at the fullscreen resolution instead of maximized.
  - `FindClosestMatchingMode()` gets no device: D3D12 devices aren't `IDXGIDevice`s, and passing one produces a DXGI debug error. That requires the format to be specified, which it is.
  - Debug builds log the requested/matched mode and the resulting swap chain state.
- **Swap chain:** created with `DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH` (the former TODO), so that resizing the buffers in fullscreen mode switches the display mode. `SwapBuffers()` only passes `DXGI_PRESENT_ALLOW_TEARING` when the swap chain is actually windowed, since tearing is invalid in exclusive fullscreen mode.
- **Primary display** (`GetPrimaryOutput()`):
  - It is the output whose monitor is `MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY)`. It's searched on the adapter in use first, then on all adapters (on hybrid graphics laptops, the monitors are connected to the integrated GPU).
  - It's used both for entering fullscreen mode and for the display mode list.
- **Display mode list** (`CheckDeviceCaps()`):
  - Only the primary display's modes are reported (like D3D9's `D3DADAPTER_DEFAULT`), instead of every output of every adapter.
  - On the dev machine (two 2560×1440 monitors and a portrait one), the client picked the portrait monitor's 1440×2560 mode as its default "highest" fullscreen resolution. That ended up as a 1440×2560 back buffer stretched over the 2560×1440 primary display.
  - Refresh rates are now rounded instead of truncated (59.951 Hz is listed as 60 Hz).
- Removed the three `// TODO: exclusive fullscreen mode` comments in `RendererNVRHI.cpp`. There are no TODOs left in `Code/Synesthesia3D/NVRHI`.

### Port log moved

- At the owner's request, this document moved from the repo root to `Code/Synesthesia3D/NVRHI/NVRHI_PORT_LOG.md`, next to the implementation (`git mv`). The git commands in the maintenance guide and the harness README were updated accordingly.

### Debug harness

- Logs display mode changes of the primary display (`EnumDisplaySettings`). That's how the 1920×1080 mode switch, and the switch back to the desktop mode, were verified.

### Testing

- Fullscreen can only be toggled from the UI, so testing used a temporary driver in `GITechDemo::Update()`, enabled by the `S3D_FULLSCREEN_TEST` environment variable and removed before committing. It ran this sequence and logged the back buffer size, `IsFullscreen()` and `GetDisplayRefreshRate()`:
  1. enter fullscreen at the default resolution;
  2. minimize the window (focus loss);
  3. restore it;
  4. leave fullscreen;
  5. enter fullscreen at 1920×1080;
  6. leave fullscreen.
- Profile run:
  - fullscreen 2560×1440@60;
  - the minimized/restored window comes back in fullscreen mode;
  - leaving fullscreen restores the maximized 2560×1440 window;
  - entering at 1920×1080 switches the display mode to 1920×1080@60 Hz, and leaving switches back to 2560×1440@59 Hz.
- Debug run (validation layers): same sequence, with no D3D12/DXGI errors or warnings. In Debug the first frame takes ~40 s, so steps 2–3 ran too close together to mean much.
- A windowed run with a resize mid-run (Profile) still works. Debug, Profile and Release build cleanly.
- Not tested: an actual alt-tab, multi-monitor fullscreen on a non-primary display, and refresh rates other than 60 Hz.

---

## Device removal (TDR) recovery, GPU frame time spikes investigation

```
Recover from D3D12 device removal in the NVRHI backend

When the GPU hangs (TDR), the driver is updated or the device is
otherwise removed, recreate the device, the swap chain and all GPU
resources, and keep rendering instead of crashing. D3D12 devices can't
be reset like D3D9 devices, so everything is rebuilt from the CPU side
copies of the resources.

Also document the GPU frame time spikes investigation (another
application rendering in the background, not the backend), the visual
parity check against D3D9, and performance notes for later.
```

### Device removal recovery

- **Detection** (`RendererNVRHID3D12::IsDeviceLost()`): `ID3D12Device::GetDeviceRemovedReason()` fails, or an earlier recreation attempt failed (`m_bDeviceRecreationPending`).
  - `SwapBuffers()`: `Present()` returning `DXGI_ERROR_DEVICE_REMOVED`/`DXGI_ERROR_DEVICE_RESET` is now logged as a warning instead of failing `S3D_VALIDATE_HRESULT`. The removal is handled at the next `BeginFrame()`.
  - `WaitForBackBuffer()` waits on the frame fence event in 100 ms steps and stops waiting if the device is lost, instead of relying on the event being signalled.
- **Recovery** (`RendererNVRHI::BeginFrame()`): before anything else (including the fullscreen-lost check), if `IsDeviceLost()`, it calls `RecreateDevice()`. If that fails, it returns false (the client skips the frame) and the next frame retries. The D3D12 implementation (`RendererNVRHID3D12::RecreateDevice()`):
  1. Logs the removal reason.
  2. `ReleaseGPUResources()` (`RendererNVRHI`):
     - `ResourceManager::UnbindAll()` releases the GPU objects of vertex formats, buffers, textures and render targets; their CPU copies are kept. It also releases the profiler's GPU results.
     - Then each shader program's `ReleaseDeviceObjects()`: `UnbindAll()` skips shader programs, because D3D9 shaders survive a device reset.
     - Then the renderer's own objects (`ReleaseDeviceObjects()`: caches, internal resources, command lists).
  3. `DestroyDeviceAndSwapchain()` (existing). The fence event wait there is now bounded (1 s) while a recreation is pending.
  4. Recreates the DXGI factory if it's no longer current (`IDXGIFactory1::IsCurrent()`, e.g. after a driver update or adapter change).
  5. `CreateDevice()` (adapter selection again) and `CreateSwapChain()` on the stored window handle.
  6. `RecreateGPUResources()` (`RendererNVRHI`):
     - the renderer's command lists and internal resources (`CreateDeviceObjects()`, now also used by `Initialize()`);
     - every shader program's `CreateDeviceObjects()`;
     - `ResourceManager::BindAll()`, which recreates and re-uploads buffers and textures from their CPU copies; render targets recreate their framebuffers lazily;
     - the viewport reset (`OnRenderTargetChanged()`) if the back buffer is the active target.
  - Exclusive fullscreen mode, if requested, is restored by the existing fullscreen-lost logic in `BeginFrame()`. `ChangeDisplayMode()` refuses to run while the device is lost, because there's no swap chain to resize.
- **Shader programs** (`ShaderProgramNVRHI`):
  - `Compile()` now keeps the bytecode, shader type, debug name and entry point.
  - The GPU objects (shader, volatile constant buffers, binding layout) moved from `Compile()`/`Reflect()` into `CreateDeviceObjects()`. Recreated constant buffers are marked dirty, so their contents are re-uploaded on the next draw.
  - `ReleaseDeviceObjects()` releases only the GPU objects. `ReleaseShader()` (used by `Unbind()` and before recompiling) also clears the bytecode and reflection tables.
  - Recreating from the kept bytecode rather than recompiling guarantees that the reflection tables (and the register handles the client caches) stay the same.
- **Profiler** (`ProfilerNVRHI`): `ReleaseGPUProfileMarkerResults()` also resets the first-timestamp origin, since a new device's timestamps have a different origin. Markers that are still open during the recreation are already handled by the result generation counter.

### Device removal testing

- **Method:** a temporary trigger in `SwapBuffers()`, removed before committing. It called `ID3D12Device5::RemoveDevice()` N and 2N seconds after the first frame, with N set by the `S3D_TEST_DEVICE_REMOVAL` environment variable.
- **Profile:**
  - two removals in one run (at ~34 s and ~64 s);
  - rendering continued: the screenshot after the second recovery shows the correct frame, UI and GPU timings;
  - clean exit.
- **Debug** (D3D12 debug layer, GPU-based validation, NVRHI validation):
  - two removals in one run;
  - the recreation itself takes ~2 s;
  - no D3D12/DXGI/NVRHI validation errors;
  - after each recreation, the pipeline (204) and binding set (125) caches were rebuilt to the same sizes as after startup;
  - clean exit (apart from the known VLD issue, now with one `D3D12SDKLayers.dll` leak per device).
  - **Pitfall:** the first frame after a recreation takes ~40 s in Debug, exactly like the first frame after startup (measured with temporary frame time logging), because of GPU-based validation at pipeline creation. A harness screenshot taken during that frame shows the previous frame's UI with seconds-long CPU pass timings and no GPU results. That's not a recovery bug; a Debug baseline run without removal looks normal.
- A Profile run with a mid-run resize still works. Debug, Profile and Release build cleanly.
- **Not tested:**
  - a real TDR (e.g. an infinite loop in a shader);
  - a driver update while running;
  - a removal during resource loading (not supported, see Known limitations).

### GPU frame time spikes: symptom

- The GPU frame time graph showed regular spikes, from ~4.5 ms to ~7–10 ms at 1440p in Profile. With vsync enabled they exceeded the vsync interval and caused stutter.

### GPU frame time spikes: investigation

- **Temporary instrumentation**, removed afterwards: `ProfilerNVRHI::UpdateGPUProfileMarkerResults()` wrote every resolved marker (frame index, label, start, duration) to a file named by an environment variable. A throwaway PowerShell script then aggregated them per frame: median, spike frames, spike period, and per-pass median vs. average in spike frames.
- **Findings:**
  - About 7% of frames exceeded 1.5× the median (4.45 ms → up to 10.3 ms).
  - The spikes came in **pairs of consecutive frames every ~100 ms**, i.e. time-based rather than frame-based (every 20–21 frames at ~210 fps).
  - **Every pass** was slower in those frames, by roughly the same factor (e.g. Lighting 2.9 → 5.8 ms, SSR 1.2 → 2.2 ms, SSAO 0.17 → 0.79 ms). That points to GPU contention rather than a specific pass.
- The same results were obtained without the debug harness attached (its 100 ms polling, including `EnumDisplaySettings`, was a suspect), with the app launched directly.
- **Cause:** the `\GPU Engine(*engtype_3D)\Utilization Percentage` performance counters showed another process using ~18% of the 3D engine while GITechDemo wasn't running. Editors throttle themselves to 10 fps in the background, and Windows time-slices the GPU between processes, so each of the editor's frames stretched two GITechDemo frames.
- **Confirmation:** with the editor closed, 2,516 frames had a median of 4.45 ms, a max of 5.83 ms, and no frame above 1.5× the median.

- No code changes for this. The "Current state" notes now say to check for other GPU clients before measuring GPU timings.

### Documentation

- "Current state":
  - visual parity confirmed by the owner;
  - borderless windowed mode is the main use case, so fullscreen edge cases are low priority;
  - new performance notes, including the Indirect Light pass, which is slower than on D3D9 and is the first thing to look at once optimization starts;
  - device removal limitations.

---

## Shared DXGI base class for the NVRHI D3D11/D3D12 backends

```
Move the DXGI parts of the NVRHI D3D12 backend into a shared base class

Adapter selection, the swap chain, presentation, resizing, exclusive
fullscreen, device recreation and the device caps only depend on DXGI,
and the upcoming D3D11 backend needs all of them. Move them into a
common base class with a few graphics API specific hooks. No behaviour
change.
```

### Structure

- New `RendererNVRHIDXGI.{h,cpp}`, between `RendererNVRHI` and `RendererNVRHID3D12`. It's Windows only, listed in `Synesthesia3D_win.vcxproj` like the D3D12 file, and compiled if `ENABLE_NVRHI_D3D11 || ENABLE_NVRHI_D3D12`.
- **Moved from `RendererNVRHID3D12.cpp`, with the same logic:**
  - the DXGI factory (constructor; `CreateFactory()`, which `RecreateDevice()` also uses) and the DXGI live object report (destructor);
  - `SelectAdapter()`;
  - `GetPrimaryOutput()`, `IsSwapChainFullscreen()`, `IsFullscreenLost()`, `CanEnterFullscreen()`;
  - `ApplyDisplayMode()`;
  - `CreateSwapChain()`, `CreateRenderTargets()` (back buffer handles + linear/sRGB framebuffers), `ReleaseRenderTargets()`, `DestroyDeviceAndSwapchain()`;
  - `SwapBuffers()`;
  - `IsDeviceLost()`, `RecreateDevice()`;
  - `CheckDeviceCaps()`;
  - `S3D_VALIDATE_HRESULT` (in the header).
- **Hooks** (pure virtual, implemented by `RendererNVRHID3D12`):
  - `IsAdapterSupported()`.
  - `CreateDevice()`/`DestroyDevice()`. `CreateDevice()` also calls `SelectAdapter()`, because D3D12's debug layer must be enabled before the adapters are probed with `D3D12CreateDevice()`.
  - `GetSwapChainDevice()`: the graphics queue on D3D12.
  - `GetAdditionalSwapChainFlags()`.
  - `OnSwapChainCreated()`/`OnSwapChainDestroying()`: D3D12 creates and destroys the frame fence and its per-back-buffer events there.
  - `GetBackBufferHandleCount()`/`GetCurrentBackBufferHandleIndex()`/`CreateBackBufferHandle()`/`ReleaseNativeBackBuffers()`. D3D11 flip-model swap chains only expose buffer 0.
  - `DrainGPU()`: the frame-fence drain before `ResizeBuffers()`.
  - `OnPresented()`: signals the frame fence.
  - `GetDeviceRemovedReason()`.
  - `QueryFormatSupport()`. It returns backend-neutral `FormatSupport` flags, which the device caps' pixel format loop uses.
  - `ConvertFormat()`.
- The NVRHI message callback (`DefaultMessageCallback`) moved to `RendererNVRHI` (`GetMessageCallback()`), since it's API-agnostic.
- `SwapChainFormat` is now a static member of `RendererNVRHIDXGI`.
- Minor changes:
  - `CreateDevice()` now returns false, instead of carrying on, when no adapter is found or device creation fails. `RecreateDevice()` uses that.
  - `CreateSwapChain()` returns false if `CreateSwapChainForHwnd()` fails.
  - The device removal messages name the API (`GetAPIName()`).
- Derived classes must call `ReleaseDeviceObjects()` and `DestroyDeviceAndSwapchain()` in their destructor, because the hooks can't be called from the base destructor. The DXGI destructor asserts this.

### Testing

- Debug, Profile and Release build cleanly.
- **Profile** (temporary `RemoveDevice()` trigger, removed again):
  - two device removals with a window resize in between, all recovered;
  - the screenshot after them shows the correct frame, UI and GPU timings;
  - clean exit.
- **Debug:**
  - the same sequence, with no D3D12/DXGI/NVRHI validation errors;
  - clean exit, apart from the known VLD issue.
- **Not re-tested:** exclusive fullscreen. `ApplyDisplayMode()` was moved verbatim. Testing it needs a temporary driver in the client.

---

## Command line backend selection

```
Select the renderer backend from the command line

Add a "-api <name>" command line argument to GITechDemo, which accepts
every graphics API known to Synesthesia3D, instead of hardcoding the
backend in the source. Unknown or disabled backends fall back to the
default (NVRHI D3D12) with a warning. The debug harness can pass
command line arguments to the app.
```

### Client/framework changes (D3D9-compatible, no renderer changes)

- **`Framework`** (`Code/AppMain/Framework/Framework.h`): new `GetCommandLineArgs()`, the arguments without the executable path. `FrameworkWin::Init()` fills it from the CRT's `__argc`/`__argv`. The client uses the ANSI character set (`CharacterSet=NotSet`), so `main.cpp` didn't need any change, contrary to the plan.
- **`GITechDemo`** (`GITechDemo.{h,cpp}`):
  - A table of command line names covers every `Synesthesia3D::API` value except `API_NONE`: `null`, `d3d9`, `d3d9on12`, `nvrhi_d3d11`, `nvrhi_d3d12`, `nvrhi_vulkan`. A `static_assert` fails if a value is added to the enum without a name.
  - It's exposed as `GITechDemo::GetAPICommandLineName()` / `FindAPIByCommandLineName()`, for reuse by a future runtime backend switch.
  - `Init()` reads `-api <name>` (case-insensitive) and replaces the hardcoded `Renderer::CreateInstance(API_NVRHI_D3D12)` and its commented-out alternatives. The default stays `nvrhi_d3d12`.
  - An unknown name logs a warning listing the valid names (`OutputDebugString`, prefixed with `[GITechDemo]`) and uses the default.
  - A backend that's disabled in `ResourceData.h` is detected after creation: `Renderer::CreateInstance()` creates a `RendererNULL`, whose `GetAPI()` is `API_NULL`. That logs a warning, destroys the instance and creates the default backend instead. At the time of this commit, this applied to `nvrhi_vulkan`, `d3d9on12` (`ENABLE_D3D9_ON_12 (0)`) and, until the next commit, `nvrhi_d3d11`. `null` itself stays selectable.
  - `GITechDemo.h` now includes `ResourceData.h`, for `Synesthesia3D::API`.

### Debug harness

- `run.ps1 -AppArgs "<args>"` is passed to the app's command line (`DebugHarness.appArgs`). The parameter isn't named `-Args`, because that clashes with PowerShell's automatic `$args`. The log starts with the full command line. The README is updated.

### Testing

Debug, under the harness:
- **No argument** and `-api nvrhi_d3d12`: D3D12 device.
- `-api d3d9`: runs on D3D9 (no D3D12 output, no leaks reported, clean exit).
- `-api nvrhi_vulkan` and `-api D3D9On12`: "not available in this build" warning, then D3D12.
- `-api foo`: "unknown graphics API" warning with the list of names, then D3D12.
- `-api null`: starts and exits cleanly.

Debug, Profile and Release build cleanly.

The Visual Leak Detector note in "Current state" is corrected. The leaks are a few D3D12 runtime-internal allocations whose count varies from run to run (also seen before the DXGI refactor), not exactly one per device.

---

## NVRHI D3D11 backend

```
Add the NVRHI D3D11 backend

GITechDemo now also runs on NVRHI's Direct3D 11 backend (-api
nvrhi_d3d11), with the same features as the D3D12 one: GPU profiler
timings, multi-threaded resource loading, resizing, exclusive
fullscreen and device removal recovery, which come from the shared
DXGI code.

NVRHI's D3D11 command lists all record into the immediate context, so
resource uploads from the loading threads now wait for the end of the
frame being recorded on that backend.
```

### `Base/` changes (D3D9-neutral)

- `ResourceData.h`: `ENABLE_NVRHI_D3D11 (1)`.
- `ResourceData.h`: new `API_MAX` at the end of `Synesthesia3D::API`, as the owner asked. It replaces the check against the last enum value from "Command line backend selection". `GITechDemo.cpp`'s `static_assert` now checks that the name table has `API_MAX - API_NULL` entries. Both switches over `API` in `Renderer.cpp` have `default` cases.

### `RendererNVRHID3D11` (new `RendererNVRHID3D11.cpp`, rewritten stub header)

It derives from `RendererNVRHIDXGI` and implements its hooks.

- **Device:**
  - `D3D11CreateDevice()` on the adapter chosen by the shared `SelectAdapter()`. `IsAdapterSupported()` checks feature level 11_0 with a null device. Feature levels are 11_1, then 11_0 (feature level 11_1 is what this machine gets).
  - It isn't created with `SINGLETHREADED`, since the loading threads create resources.
  - Debug builds enable `D3D11_CREATE_DEVICE_DEBUG`, retrying without it if the Graphics Tools aren't installed. The `ID3D11InfoQueue` breaks on warnings, errors and corruption. Only `DEVICE_DRAW_RENDERTARGETVIEW_NOT_SET` is deny-listed (pre-emptively), the D3D11 equivalent of the deny-listed D3D12 message about depth-only passes whose pixel shaders output color. No other D3D11 debug layer message came up.
  - `nvrhi::d3d11::createDevice({ GetMessageCallback(), immediateContext })`, plus the NVRHI validation layer in Debug.
  - The immediate context is made multithread protected (`ID3D11Multithread::SetMultithreadProtected(TRUE)`); see Threading.
  - **Frame pacing:** `IDXGIDevice1::SetMaximumFrameLatency(3)`, the same number of frames in flight as D3D12. Present blocks when too many frames are queued, and `WaitForBackBuffer()` isn't overridden.
    - The first version used `DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT` and waited on it in `WaitForBackBuffer()`. The Debug run then reported `DXGI ERROR: SetFullscreenState: SwapChains using DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT cannot go fullscreen`, so it was replaced.
- **Back buffers:** a D3D11 flip-model swap chain only exposes buffer 0, which is always the current back buffer. So there's one NVRHI handle (`createHandleForNativeTexture(D3D11_Resource)`) with linear and sRGB framebuffers. The sRGB RTV on the UNORM back buffer is accepted, as on D3D12.
- `DrainGPU()`: `ClearState()` + `Flush()`. `ResizeBuffers()` needs the context's bindings to the back buffer released; NVRHI's `waitForIdle()` has already run.
- `GetDeviceRemovedReason()` comes from `ID3D11Device`, `QueryFormatSupport()` from `CheckFormatSupport()`, and `ConvertFormat()` from `nvrhi::d3d11::convertFormat()`.
- **`GPUTimestampQueriesD3D11`:**
  - Each frame slot (4 × 512) has one `TIMESTAMP_DISJOINT` query and `TIMESTAMP` queries, issued directly on the immediate context.
  - That ordering is correct, because NVRHI's D3D11 command lists execute their commands as they're recorded.
  - Results are read with `GetData(DONOTFLUSH)`.
  - A frame is complete when its disjoint query is. Disjoint frames, or timestamps that aren't ready, return nullptr and the frame's results are discarded.

### Shared-layer changes

- **`RendererNVRHI`:** new virtual `SupportsConcurrentCommandLists()` (default true; D3D11 returns false).
  - When false, `BeginFrame()` locks `m_tUploadMutex` (recursive) before opening the frame command list, and `EndFrame()` unlocks it after executing it.
  - Other threads' `ExecuteCommands()` therefore record their uploads between frames. On D3D11 that's on the same immediate command list object, which is never open twice.
  - The render thread's own uploads during a frame still go into the frame command list.
  - D3D12 is unchanged.
- **`GPUTimestampQueriesNVRHI`** (`RendererNVRHI.h`):
  - New `BeginFrame(commandList, frameSlot)`, a no-op by default. `ProfilerNVRHI::IssueDisjointQueryBegin()` calls it after the frame list is opened.
  - `GetFrequency()` became `GetFrequency(frameSlot)`; D3D12 returns the queue's constant frequency.
  - `GetTimestamps()` is no longer const and may return nullptr.
- **`ProfilerNVRHI`:**
  - `IssueDisjointQueryEnd()` always calls `Resolve()` on active frames, even with 0 timestamps, so D3D11's disjoint query is always ended. The frame only becomes pending if it has timestamps.
  - `UpdateGPUProfileMarkerResults()` reads the frequency per slot, and discards a frame's results if its timestamps are nullptr.
- **`ShaderProgramNVRHI`:** constant buffer sizes, and their CPU copies, are rounded up to 256 bytes.
  - Reason: NVRHI's D3D11 backend binds constant buffer ranges with `XSSetConstantBuffers1()` in units of 16 constants (256 bytes), which could otherwise extend past the end of the buffer.
  - It's harmless on D3D12, whose CBVs are 256-byte aligned anyway.
- `Synesthesia3D_win.vcxproj` (+ filters): added `RendererNVRHID3D11.cpp`.

### Testing

**D3D11, Debug** (D3D11 debug layer + NVRHI validation):
- startup, rendering, a mid-run resize, and a close during loading;
- no D3D11, DXGI or NVRHI validation messages, apart from the waitable-object error above, which is fixed;
- 3 more Debug runs and 1 Profile run with multi-threaded loading, all clean.

**D3D11, Profile:**
- Correct frame, UI and GPU timings on the first run.
- Numbers are in "Current state" → Performance notes.
- In Debug, the shadow map pass showed ~19 ms of GPU time; that's debug layer overhead, since it's 0.25 ms in Profile.

**Regressions:**
- D3D12 Profile: GPU timings still work after the interface change.
- D3D9 Debug: clean.
- Debug, Profile and Release build cleanly.

**Real TDRs** (`dxcap -forcetdr`, elevated, with the owner's OK):
- **D3D11 Debug:**
  - The device was removed with `0x887a0007` (`DXGI_ERROR_DEVICE_RESET`), recreated in ~2.4 s, and kept rendering with correct UI and GPU timings.
  - **Found:** NVRHI's D3D11 `waitForIdle()` polls an event query and asserts `SUCCEEDED(hr)` (`d3d11-queries.cpp:114`), because `GetData()` returns `DXGI_ERROR_DEVICE_REMOVED` on a removed device.
  - **Fixed** without touching NVRHI: `RendererNVRHI::ReleaseDeviceObjects()` and `RendererNVRHIDXGI::ReleaseRenderTargets()` skip `waitForIdle()` when `IsDeviceLost()`. A removed device has no work left to wait for, and on D3D12 that call returned immediately anyway.
  - Re-tested: no asserts.
- **D3D11 Profile:** recovered; afterwards 4.46 ms GPU / 2.1 ms CPU with a flat frame time graph. The Debug run's graph alternated between 28 and 56 ms after the TDR; that's Debug-only.
- **D3D12 Profile:** recovered with correct rendering and GPU timings. It's the first test against a real TDR rather than `RemoveDevice()`. This run shared the GPU with a D3D11 Debug instance (one TDR hits both), hence the spiky frame time graph.

**Not tested yet:**
- D3D11 exclusive fullscreen;
- a RenderDoc capture.
- The owner should also check visual parity with D3D12/D3D9.

---

## Port log corrections

```
Correct stale information in the NVRHI port log

Fix statements in the port log and the debug harness README which no
longer matched the code: where the Windows-only backend files are
listed, which files link which libraries, the half-pixel offset notes,
and what the harness's screen grabs can capture.

Also stop referring to commit hashes in the log: sections are titled
with a description of their work, and refer to each other by title.
```

Documentation only.

- **Log conventions** (owner's request): section titles no longer start with a commit hash, and the last section is no longer titled "This commit". The section header levels already separate the sections, and each commit's log changes can be seen with a diff.
  - Cross-references between sections use section titles instead of hashes.
  - The maintenance guide at the top describes the new conventions.
  - The git history was rewritten (`git filter-branch`), so that every commit's version of the log follows the same conventions; all commits after the baseline got new hashes. Messages, authors and dates are unchanged, and the commits are signed as before.

Checked against the code:

- **"Current state":**
  - The project-file note: the DXGI/D3D11/D3D12 files are in `Synesthesia3D_win.vcxproj`, not `Synesthesia3D.vcxitems`.
  - Which files link `d3dcompiler`/`dxguid`.
  - "no debug layers" in Profile, for both APIs.
  - The harness logs all D3D11/D3D12/DXGI debug layer output.
  - The D3D11 plan list is now the list of the three commits that implemented it.
  - The `Base/` note is limited to changes made for the port.
- **Screenshots:**
  - The harness's second output, `shot_<Tag>_screen.png`, is documented (here and in `Tools/DebugHarness/README.md`).
  - GDI grabs only show the wallpaper at the console session, but capture window contents (D3D9 included) over Remote Desktop.
- **Half-pixel offset** ("Implement NVRHI D3D12 backend (first pass)" investigation summary): the note said the UI bakes the offset into its projection matrix. That was the baseline state, which that commit changed. It's now worded as such, with where the `D3D9` define comes from: `ShaderProgramD3D9` defines it, NVRHI doesn't, and `Common.hlsli`'s `#define D3D9` is IntelliSense-only.
- In "Command line backend selection", "this currently applies to" now reads "at the time of this commit".
- **Verified unchanged:**
  - no TODOs in `Code/Synesthesia3D/NVRHI`;
  - `CopyColorBuffer()` asserts, alpha test warns, `VAT_SHORT*` and W-buffering assert;
  - the half-pixel mechanics (the UI uses L/T = 0 in `UIPass.cpp`, and `UI.hlsl` calls `PatchVSOutputPositionForHalfPixelOffset()`).

---

## Vendor DXC, the Vulkan validation layer and SPIRV-Reflect

```
Vendor DXC, the Vulkan validation layer and SPIRV-Reflect

The NVRHI Vulkan backend needs a shader compiler that emits SPIR-V, a
validation layer for Debug builds and SPIR-V reflection. Vendor all
three under Code/Synesthesia3D/External, so that a checkout of the
repository builds and runs without the Vulkan SDK:

- DXC v1.9.2609 (dxcompiler.dll, dxil.dll, dxc.exe, headers). It will
  also replace FXC for D3D12. The Windows SDK's DXC can't be used: it's
  built without SPIR-V code generation.
- VK_LAYER_KHRONOS_validation, from Khronos' nightly Windows build of
  2026-12-05 (the only Windows binaries they publish).
- SPIRV-Reflect, tag vulkan-sdk-1.4.363.0, as source.

The Synesthesia3D post-build step copies the DXC DLLs to the output
folder in every x64 configuration, and the validation layer to
VulkanLayers/ in Debug x64. Nothing uses them yet.
```

First step of the Vulkan backend plan (see "Current state"). Nothing loads or compiles the new files yet; the following steps start using them.

### Vendored files

Each folder has a `README.md` (version, source URL, contents, how it's deployed) and the upstream license files. All files are unmodified upstream copies, x64 only like NVRHI (~47 MB in total).

| Folder | Contents | License |
|---|---|---|
| `External/DXC` | `bin/x64/{dxcompiler,dxil}.dll`, `bin/x64/dxc.exe` (for command-line shader checks), `inc/` (`dxcapi.h`, `d3d12shader.h`, ...) | NCSA (LLVM) + MIT; `dxil.dll` is Microsoft-licensed distributable code with distribution requirements (`LICENSE-MS.txt`) |
| `External/VulkanValidation` | `bin/x64/VkLayer_khronos_validation.{dll,json}` | Apache 2.0 |
| `External/SPIRV-Reflect` | `spirv_reflect.{c,h}`, `include/spirv/unified1/spirv.h` | Apache 2.0 |

Not vendored:
- The Vulkan loader. `vulkan-1.dll` is installed with every Vulkan-capable driver. The prebuilt NVRHI DLL doesn't import it: `dumpbin /dependents` lists only `d3d12.dll` and the CRT, so the loader is loaded dynamically and no import library is needed.
- The Vulkan headers. `vulkan.hpp` included, they're already in `External/NVRHI/thirdparty/Vulkan-Headers` (`VK_HEADER_VERSION` 328).
- `dxv.exe`, the DXC import libraries (DXC will be loaded with `LoadLibrary`), and arm64/x86 binaries.

### Build changes (`Synesthesia3D_win.vcxproj`)

- The post-build step copies `External/DXC/bin/x64/*.dll` to the output folder (Debug, Profile, Release x64).
- In Debug x64 it also copies the validation layer to `<output>/VulkanLayers/`. That's a separate folder because the loader treats every `.json` in a layer path as a manifest. The Vulkan backend will point `VK_ADD_LAYER_PATH` at it.
- The clean step deletes these files again.

### Findings for the next steps

These came from a prototype on a scratch copy of `Data/shaders`, outside the repo.

- **DXC errors on the current shaders:**
  - ~1090 from `sampler1D/2D/3D/CUBE`;
  - 150 from non-integral or non-constant `static const` struct members (`float3`/`float` constants, `ceil(sqrt(...))`) in headers that are also included from C++;
  - 1 from a `case` label in `UI.hlsl` that jumps past a variable initialization;
  - 1 from `const float3 kernel[] = RSMCommonParams.KernelApplyPass;` in `RSMCommon.hlsli`, an unsized array copy that DXC turns into an out-of-bounds access.
- **With the fixes planned for step 2**, all 58 entry points compile with DXC DXIL SM 6.0 (HLSL 2018 and 2021), DXC SPIR-V (`-fspv-target-env=vulkan1.2 -fvk-use-dx-layout`), FXC SM5 without `/Gec`, and FXC SM3 with the D3D9 defines.
- **Resource structs:**
  - A global `struct { Texture2D Texture; SamplerState Sampler; } Name;` is accepted by all of them and is flattened into `Name.Texture`/`Name.Sampler` in reflection (FXC SM5, DXIL and SPIR-V alike).
  - A `static const` struct initialized from separate texture/sampler globals is rejected by DXC ("local resource not guaranteed to map to unique global resource").
- **The planned client wrapper works with FXC SM3:**
  - functions can be overloaded on `sampler1D`/`sampler2D`/`sampler3D`/`samplerCUBE`;
  - `typedef sampler2D Sampler2D;` works;
  - the name `Sampler2D` isn't mistaken for a keyword by FXC SM5 or DXC.
- **SPIR-V bindings:**
  - Without explicit `register()`s, DXC numbers bindings sequentially within the set (including unused declared resources) and ignores `-fvk-{t,s,b,u}-shift`.
  - `-fvk-auto-shift-bindings` doesn't help: in a test, the cbuffer and the flattened texture member got their shifts but the flattened sampler member didn't.
  - `-auto-binding-space N` does move all resources to descriptor set N.
  - Hence the plan to take binding slots from SPIRV-Reflect, with NVRHI's Vulkan binding offsets set to 0.
- **NVRHI Vulkan facts:**
  - the viewport is flipped with a negative height (`vulkan-graphics.cpp`), so no `-fvk-invert-y` is needed;
  - typeless textures get `eMutableFormat`, so sRGB views and sampled depth will work;
  - queues use timeline semaphores (Vulkan 1.2).

### Testing

- Debug, Profile and Release x64 build. The DLLs (and, in Debug, `VulkanLayers/`) are in the output folders.
- Runtime behaviour is unchanged: nothing loads the new files yet.

---

## Shaders compile with DXC: client texture sampling layer, real 1D textures

```
Make the shaders compile with DXC, and use real 1D textures

DXC (needed for SPIR-V) doesn't support the D3D9-style samplerXD/tex*D
syntax that the NVRHI backend compiled with FXC's backwards
compatibility mode.

The engine doesn't provide a shader abstraction layer: it identifies
the target through defines (D3D9 or NVRHI, and now NVRHI_D3D11/
NVRHI_D3D12) and expects shaders to use the target's syntax. GITechDemo
brings its own layer in Common.hlsli: Sampler1D/2D/3D/Cube wrap a
samplerXD on D3D9 and a texture + sampler state struct elsewhere, and
SampleTexture()/SampleTextureLevel() sample them. All texture sampling
is migrated to it. Also turn the constant holder structs shared with
C++ into namespaces, add braces around a case in UI.hlsl and give the
RSM kernel copies explicit sizes, which DXC requires.

The NVRHI backend no longer compiles with /Gec. It pairs textures and
samplers by their Name.Texture/Name.Sampler names, and creates 1D
textures as real Texture1Ds instead of Wx1 2D textures.

All 58 entry points now compile with FXC SM3/SM5 and DXC DXIL/SPIR-V
(new Tools/ShaderCheck/check.ps1). The D3D9 SM3 output is unchanged
apart from register allocation.
```

Second step of the Vulkan backend plan (see "Current state"). Visual output is unchanged on all backends.

### Engine changes (`Code/Synesthesia3D/NVRHI`)

- **`ShaderProgramNVRHI`:**
  - FXC no longer uses `D3DCOMPILE_ENABLE_BACKWARDS_COMPATIBILITY`: shaders must use SM4+ syntax.
  - New define with the graphics API, `NVRHI_D3D11` or `NVRHI_D3D12`, from the new `RendererNVRHI::GetShaderTargetDefine()` (implemented by `RendererNVRHID3D11`/`D3D12`).
  - The class documentation lists the defines and the sampler naming convention. The engine provides no shader abstraction layer (owner decision): clients preprocess their shaders, or branch on the defines.
  - Reflection pairs a texture `Name.Texture` with a sampler `Name.Sampler`, which is how FXC/DXC name the members of a global `struct { TextureXD Texture; SamplerState Sampler; } Name;`. The pair is reported as one `IT_SAMPLER*` constant `Name` with the `s#` slot as its register index, as before. Textures or samplers that don't follow the convention assert.
  - Removed the `D3DPreprocess()` pass and `IsDeclaredAs()`. They recovered `sampler1D` declarations, which `/Gec` reported as `Texture2D`.
- **Real 1D textures:**
  - `TextureTypeNVRHI[TT_1D]` is now `TextureDimension::Texture1D` (`MappingsNVRHI.cpp`). The 1D dummy texture follows automatically.
  - New `FS_TEXTURE1D` format support flag, queried from `D3D11_FORMAT_SUPPORT_TEXTURE1D` / `D3D12_FORMAT_SUPPORT1_TEXTURE1D` for the TT_1D entries of the device caps.
  - `TextureNVRHI` asserts that 1D textures have a height and depth of 1.

### Client changes (D3D9-compatible)

- **`Data/shaders/Common.hlsli`: texture sampling layer**, documented in a comment block there.
  - Under `D3D9`, `Sampler1D/2D/3D/Cube` are `typedef`s of `sampler1D/2D/3D/CUBE`. Elsewhere they're `struct { Texture1D/2D/3D/Cube Texture; SamplerState Sampler; }`.
  - `SampleTexture(s, coord)` and `SampleTextureLevel(s, coord, mip)` are overloaded on these types. They map to `tex*D()`/`tex*Dlod()` on D3D9, and to `Sample()`/`SampleLevel()` elsewhere.
  - Coordinates are `float` (1D), `float2` (2D) or `float3` (3D/Cube), instead of the `tex*Dlod()` `float4` packing.
  - `TEXTURE_*_RESOURCE()` declares the wrapper types. They stay the dual-language declaration macros: `AppResources.h` redefines them for C++.
- **Call sites:**
  - All 122 `tex*D[lod]()` calls now use the wrappers (converted with a script that parses the arguments). The `sampler2D` parameters of the helper functions are now `Sampler2D` (`Utils.hlsli` PCF functions, `PostProcessingUtils.hlsli`, `AnamorphicLensFlareBlur.hlsl`, `SphericalLensFlareFeatures.hlsl`).
  - `FXAA.hlsl` (third-party) only had its `FXAA_HLSL_3` `FxaaTex`/`FxaaTexTop`/`FxaaTexOff` macros redirected to the wrappers. Its inactive paths (360, PS3, GLSL) are untouched.
  - **`PostProcessingUtils.hlsli` used to `#define tex2D(tex, tc) tex2Dlod(tex, float4((tc).xy, 0.f, 0.f))`**, so every `tex2D()` after it (in the including file, and in headers included later) sampled mip 0. `LensFlareApply.hlsl` `#undef`s it for its pixel shader. The macro and the `#undef` are gone; the affected calls are now explicit `SampleTextureLevel(..., 0.f)`:
    - `.hlsl` files including `PostProcessingUtils.hlsli` (except `LensFlareApply.hlsl`'s pixel shader);
    - `RSMCommon.hlsli`;
    - `PostProcessingUtils.hlsli` itself;
    - the PCF functions in `Utils.hlsli`. Their only users, `DirectionalLight.hlsl` and `DirectionalLightVolume.hlsl`, include `PostProcessingUtils.hlsli` before `Utils.hlsli`.

    All other calls use `SampleTexture()`. `tex2Dlod()`/`tex3D()`/`texCUBE()` etc. were never affected by the macro. A comment in `PostProcessingUtils.hlsli` describes the convention now.
  - FXAA's macros pass the mip as `0.f`. With the untyped literals `0.0`/`0` passed to the overloaded `SampleTextureLevel()`, FXC SM5 crashed ("internal error: compilation aborted unexpectedly").
- **DXC fixes:**
  - The constant holder structs `BRDF`, `BilateralBlurUtils`, `BokehDofUtils`, `CSM`, `PostProcessingUtils`, `RSM` and `Utils` are now namespaces. They're shared with C++ (`HLSL::Utils::PoissonDiskSampleCount` etc. compile unchanged), and DXC rejects non-integral or non-constant in-class initializers of static members.
  - Braces around `case 4:` in `UI.hlsl`, where a jump to a case label bypassed a variable initialization.
  - `RSMCommon.hlsli` copies the kernel arrays with explicit sizes. DXC turned `const float3 kernel[] = ...;` into an out-of-bounds access.
  - Commented-out sampling code and comments mentioning `tex*D()` were updated too.
- **`Code/AppMain/GITechDemo.vcxitems`:** the build-time SM3 compile of every shader (custom build steps with the DirectX SDK's `fxc.exe`) now passes `/D D3D9`, like `ShaderProgramD3D9`. Without it, the shaders take the non-D3D9 branch of the layer, which SM3 can't compile.

### Tooling

- New `Tools/ShaderCheck/check.ps1`, see "Verification tooling".

### Testing

- **ShaderCheck:** all 58 entry points compile without warnings for `d3d9` (FXC SM3), `nvrhi_d3d11` (FXC SM5), `nvrhi_d3d12` (DXC DXIL SM 6.0) and `nvrhi_vulkan` (DXC SPIR-V). Before the change: 58/30/0/0.
- **D3D9 shader output:** ShaderCheck's SM3 disassembly (`-AsmDir`), before and after.
  - 50 of 58 entry points are identical.
  - The other 8 have the same texture instructions (`texld`/`texldl` per sample, i.e. the same mip selection everywhere). Their constants are numbered in a different order (ASCIIEffect, Downsample, RSMUpscale, ...). MotionBlur has one extra `mov` that copies the input texture coordinate before the loop.
- **Build:** Debug, Profile and Release x64, including the build-time SM3 compile with the DirectX SDK's FXC.
- **Profile harness**, D3D12 and D3D11 (with baseline runs of HEAD's shaders on the same binaries, from a temporary `Data` folder): same image quality. The camera position differs because the screenshot is taken at a fixed time on a timed camera path. No errors in the logs.
- **Debug harness:**
  - D3D11 (with a resize) and D3D12 (with a resize): no debug layer, GPU-based validation or NVRHI validation messages.
  - D3D9 (`-api d3d9`): D3DX compiles the shaders at runtime, and the frame renders correctly (screen grab over Remote Desktop).
  - VLD reported the known `ole32.dll` leaks (D3D11: 3, D3D12: 1, D3D9: 6). D3D9 reports the same 6 with HEAD's shaders, so they're environmental (Remote Desktop session), see "Known limitations".

---

## D3D12 compiles shaders with DXC (DXIL)

```
Compile D3D12 shaders with DXC (DXIL), keep FXC for D3D11

Step 3 of the Vulkan plan: the shaders now go through the compiler that
Vulkan will use (DXC), on a backend that PIX can debug. D3D11 needs
DXBC, so it keeps FXC.

A new ShaderCompilerNVRHI module compiles shaders with FXC (DXBC) or
with the vendored DXC (DXIL SM 6.0, loaded from the Synesthesia3D DLL's
directory), for both the client's shader programs and the renderer's
internal shaders. The backends choose the format through
RendererNVRHI::GetShaderBytecodeFormat(). Shader reflection uses one
walker for the D3D11 and D3D12 reflection interfaces. D3D12 device
creation now checks for Shader Model 6.0 support.

Visual Leak Detector is paused while DXC runs: it misattributes DXC's
allocations, and tracking them made Debug loading take ~45 s longer.
Two static shader constants are now written as plain constant
expressions, because their DXC-generated initialization functions made
the D3D12 debug layer print debug information errors to the console.

The debug harness starts the app with _NO_DEBUG_HEAP=1: under the
Windows debug heap, concurrent DXC compilations were ~30 times slower.
```

Third step of the Vulkan backend plan (see "Current state").

### Engine changes (`Code/Synesthesia3D/NVRHI`)

- **New `ShaderCompilerNVRHI.{h,cpp}`** (in `Synesthesia3D.vcxitems`), which compiles a `ShaderCompileDesc` (format, stage, entry point, file or source string, defines) into a `ShaderCompileResult` (bytecode, DXIL reflection data, messages).
  - **DXBC:** FXC, through `D3DCompileFromFile()`/`D3DCompile()` (moved here from `ShaderProgramNVRHI`/`RendererNVRHI`), with the same flags as before.
  - **DXIL:** DXC, through `IDxcCompiler3`, with `vs_6_0`/`ps_6_0` and the default include handler (includes are relative to the source file).
    - Flags: Debug `-Od`, Profile/Release `-O3`. Debug and Profile also get `-Zi -Qembed_debug`, so that PIX shows the source.
    - Reflection comes from `DXC_OUT_REFLECTION` and `IDxcUtils::CreateReflection()`.
  - **Loading `dxcompiler.dll`:** loaded on first use, by full path from the directory of the Synesthesia3D DLL (where the post-build step copies it), so that another `dxcompiler.dll` on the search path can't be used instead. `dxil.dll` (DXIL signing) is loaded from the same directory right after.
  - **Reflection:** `ReflectDXBC()`/`ReflectDXIL()` create the `ID3D11ShaderReflection`/`ID3D12ShaderReflection` interface and pass it to a callback, so that no DXC object outlives the VLD pause (see below).
  - **Threading:** compilation runs concurrently on the resource loading threads. Each DXC compilation creates its own `IDxcUtils`/`IDxcCompiler3`, since DXC objects aren't thread safe. Reusing them per thread made no measurable difference.
- **`ShaderProgramNVRHI`:**
  - `Compile()` fills a `ShaderCompileDesc` with the defines it used before, and takes the format from `RendererNVRHI::GetShaderBytecodeFormat()`.
  - `Reflect()` uses `ReflectD3D<Traits>()`, the previous reflection code as a template over `ReflectionD3D11`/`ReflectionD3D12` traits (the two interfaces only differ in their type names). `GetTypeSizeSM5()`, `BuildRepackTable()` and `GetInputType()` are templates too.
- **`RendererNVRHI`:**
  - new pure virtual `GetShaderBytecodeFormat()`: `DXBC` in `RendererNVRHID3D11`, `DXIL` in `RendererNVRHID3D12`;
  - `CompileInternalShader()` (mip generation shaders) uses `ShaderCompilerNVRHI` with the same format, so a D3D12 pipeline never mixes DXBC and DXIL.
- **`RendererNVRHID3D12::CreateDevice()`** checks `D3D12_FEATURE_SHADER_MODEL` for 6.0, and fails device creation otherwise.

### Visual Leak Detector and DXC (Debug builds)

- **The symptoms**, while tracking DXC's allocations:
  - VLD logged hundreds of "New allocation at already allocated address" messages and reported DXC's lifetime allocations as leaks.
  - It crashed on exit.
  - It made Debug loading take ~47 s instead of ~2 s, the window showing at 47.7 s.
- `VLDDisableModule()` on `dxcompiler.dll`/`dxil.dll` had no effect.
- **The fix:** `ShaderCompilerNVRHI` pauses VLD on the current thread (`VLDDisable()`/`VLDRestore()`, `DXCLeakDetectionPause`) for the whole lifetime of the DXC objects of a compilation or reflection.
- **What's left on D3D12 Debug**, all in the D3D12 runtime and VLD, see "Known limitations":
  - a few "already allocated" messages during the first frames' pipeline creation (pausing VLD around `createGraphicsPipeline()` didn't help);
  - VLD's known first-chance access violation on exit.

### Debug-only console output from the D3D12 debug layer

- **The output:** Debug D3D12 runs printed LLVM debug information verifier messages to the console (stderr): "!dbg attachment points at wrong subprogram for function".
- **Where it comes from:**
  - `dxc.exe` with the same flags doesn't print them, and its output does contain the debug information.
  - The D3D12 runtime/debug layer prints them while processing the DXIL (more of them with GPU-based validation, but some without it too).
- **The cause:** all of them were about the initialization functions that DXC generates for two `static const` variables whose initializers aren't constant expressions:
  - `PostProcessingUtils::LumaCoef = REC601LumaCoef` (reads another variable);
  - `CSM::CascadesPerRow = ceil(sqrt(CascadeCount))` (function calls).
- **The fix (client shader change, D3D9-compatible):**
  - `LumaCoef` now repeats the REC.601 values;
  - `CascadesPerRow` is set to 2 directly (owner change), since `CascadeCount` is hardcoded to 4 anyway.

  A comment in `PostProcessingUtils.hlsli` explains why. stderr is now empty on Debug D3D12, and the D3D9 SM3 output of all 58 entry points is identical to before.

### Debug harness

- **`DebugHarness.cs`** starts the app with `_NO_DEBUG_HEAP=1`.
  - Under the Windows debug heap, which Windows uses for processes started under a debugger, concurrent DXC compilations took ~30× longer.
  - Measured in Profile on D3D12, 58 entry points on 24 loading threads, from the first to the last compilation:

    | | Concurrent | Serialized with a mutex |
    |---|---|---|
    | Debug heap | 4.6 s (window at 9.4 s) | 2.4 s |
    | `_NO_DEBUG_HEAP=1` | **0.2 s** (window at 3.0 s) | 1.0 s |

  - Visual Studio disables the debug heap by default as well, so only the harness was affected. That's why DXC isn't serialized.
- **`README.md`** documents this, and the out-of-order window size lines (use the earliest one).

### Testing

- Debug, Profile and Release x64 build. ShaderCheck: all four targets compile all 58 entry points without warnings.
- **Profile, D3D12:** frame identical to the FXC version (screenshot time shifted by the longer load time to get the same camera position), no errors.
  - GPU times are within ~2% per pass, except Indirect Light (1.01 vs 0.83 ms), see "Performance notes".
  - Window shown after 3.7 s.
- **Profile, D3D11** (still FXC, through the new module): no errors, window shown after 2.7 s.
- **Debug, D3D12 and D3D11** (with resizes): no debug layer, GPU-based validation or NVRHI validation messages. Window shown after 2.3 s (D3D12) and 1.7 s (D3D11).
- Not tested: a PIX capture of the DXIL shaders (source view through the embedded debug information).

---

## Unused TEXCOORD input removed from the full-screen vertex shaders

```
Remove the unused TEXCOORD input from the full-screen vertex shaders

18 full-screen vertex shaders declared a TEXCOORD input that they never
read: they compute the texture coordinate from the position. The
full-screen triangle's vertex format doesn't provide it either, so the
NVRHI backends fed it from a zero vertex buffer. DXC's SPIR-V output
drops such unused inputs, which showed up as a difference while
verifying the SPIR-V reflection.
```

Client shader change (D3D9-compatible), found while verifying the SPIR-V reflection (see "SPIR-V compilation and reflection"). It's committed separately, before that work.

- **The change:** `float2 texCoord : TEXCOORD` is removed from the `vsmain()` parameters of ASCIIEffect, AnamorphicLensFlareBlur, AnamorphicLensFlareFeatures, BilateralBlur, Bloom, BokehDoF, ColorCopy, Downsample, FXAA, HDRToneMapping, LensFlareApply, LumaAdapt, LumaCapture, MotionBlur, NearestDepthUpscale, SSAO, ScreenSpaceReflection and SphericalLensFlareFeatures.
- **Not changed:**
  - `UI.hlsl` reads its `TEXCOORD` input, so it keeps it.
  - `DepthPass.hlsl` was a candidate for including `Common.hlsli` instead of `Utils.hlsli` (its SPIR-V had 3 unused constant buffers from `Utils.hlsli` in Debug). It keeps `Utils.hlsli`, because it calls `PatchVSOutputPositionForHalfPixelOffset()`. The unused constant buffers are only in `-Od` SPIR-V; `-O3` removes them, like DXBC/DXIL.

### Testing

- ShaderCheck: all 58 entry points compile for all four targets. Debug and Profile x64 build, including the build-time SM3 compile.
- Debug D3D12 (no validation messages, with the SPIR-V reflection check of the next section enabled: no unused inputs anymore), Profile D3D11 (the frame renders normally, post-processing included), Debug D3D9: no errors.

---

## SPIR-V compilation and reflection

```
Add SPIR-V shader compilation and reflection

Step 4 of the Vulkan plan: ShaderCompilerNVRHI can compile shaders to
SPIR-V with DXC (Vulkan 1.2, D3D constant buffer packing, descriptor
set 0 for vertex and 1 for pixel shaders), and ShaderProgramNVRHI
reflects them with SPIRV-Reflect into the same tables as the D3D
reflection: constant buffers and their SM3 repack tables, texture/
sampler pairs and the vertex shader inputs with their locations.

Samplers now have a separate index for the base interface's 16 texture
and sampler state slots: SPIR-V binding numbers are shared by all
resources of a stage, so they can't be used for that like D3D's s#.

A development check (S3D_NVRHI_CHECK_SPIRV_REFLECTION) compiles every
D3D shader to SPIR-V as well and compares the reflection tables. All 58
entry points match on D3D11 and D3D12. Nothing uses SPIR-V yet: the
Vulkan backend is the next step.
```

Fourth step of the Vulkan backend plan (see "Current state"). There's no Vulkan device yet, so the SPIR-V path was verified against the DXBC/DXIL reflection while running on D3D11/D3D12.

### `ShaderCompilerNVRHI`

- New `ShaderBytecodeFormat::SPIRV`, compiled by DXC with:
  - `-spirv -fspv-target-env=vulkan1.2`;
  - `-fvk-use-dx-layout`: constant buffers keep the D3D packing rules, so the offsets (and the client's SM3→SM5 repacking) are the same as in DXBC/DXIL;
  - `-auto-binding-space 0` for vertex shaders, `1` for pixel shaders, which puts each stage's resources in its own descriptor set, matching the per-stage binding layouts;
  - in Debug/Profile, `-Zi`, which emits `OpSource`/`OpLine` debug information (no SPIR-V extension needed). `-Qembed_debug` is DXIL only.
- **Richer SPIR-V debug information isn't possible with the client's texture sampling layer:**
  - Every `-fspv-debug=` mode other than `line` (`vulkan`, `vulkan-with-source`, `rich`, `rich-with-source`) fails with "failed to legalize SPIR-V: Variable cannot be replaced: invalid instruction" (a `DebugGlobalVariable`).
  - A minimal repro shows the cause: any global struct containing resources. Vulkan forbids such structs, so DXC splits them into separate variables, but its debug information still refers to the struct. Separate texture/sampler globals work. The bug is in DXC 1.9.2609 and in the latest release, 1.10.2611.
  - Building the struct from separate globals (`static const Sampler2D n = { n_Texture, n_Sampler };`) doesn't help: it fails Vulkan validation (`VUID-StandaloneSpirv-None-04667`, struct with resources).
  - So it would take dropping the struct wrappers from `Common.hlsli` (separate globals, helpers taking two parameters).
  - For now the shaders keep the line-level information. RenderDoc's HLSL-level shader debugging (locals) on Vulkan needs the richer format, but the same shaders can be debugged at the source level on D3D12 with PIX.
- New `ReflectSPIRV()`, which creates a SPIRV-Reflect shader module for a callback, like `ReflectDXBC()`/`ReflectDXIL()`.
- SPIRV-Reflect (`External/SPIRV-Reflect/spirv_reflect.c`, vendored in "Vendor DXC, the Vulkan validation layer and SPIRV-Reflect") is now compiled as C in `Synesthesia3D.vcxitems`, without the precompiled header. The vendored file is unmodified (unlike `lz4.c`, which was patched to include `stdafx.h`). It builds without warnings with the project's settings.

### `ShaderProgramNVRHI`

- **`ReflectSPIRV()`**, the SPIR-V counterpart of `ReflectD3D<>()`, fills the same tables.
  - **Constant buffers:**
    - the binding number is the slot;
    - the size is the block size rounded up to 256 bytes;
    - each block member becomes a constant, with a repack table from `BuildRepackTableSPIRV()`.
  - **Matrices:** in memory, a matrix is a sequence of vectors 16 bytes apart: its SPIR-V rows if it's decorated `RowMajor`, its SPIR-V columns otherwise. DXC swaps HLSL's rows and columns in SPIR-V, and `column_major` becomes `RowMajor`, so these are the same vectors as in the D3D layout, and each is one SM3 register.
    - SPIRV-Reflect reports a `MatrixStride` of 0 for arrays of matrices, so 16 is used then. The check found this: `FrameParams.DirectionalLightViewProjMat[]` and `CSMParams.CascadeProjMat[]`.
  - **Constant metadata** (rows, columns, elements, members) follows the D3D conventions. For a struct, D3D reports one row, and its total number of 32 bit components as the column count.
  - **Samplers and textures:** `SAMPLER` and `SAMPLED_IMAGE` bindings are paired by name (`Name.Sampler`/`Name.Texture`, the same naming as DXBC/DXIL). The dimension comes from the image type. Each stage's set is asserted.
  - **Vertex shader inputs:**
    - DXC names them `in.var.<SEMANTIC>` (e.g. `in.var.TEXCOORD0`), so the semantic and index are parsed from the name. That avoids `-fspv-reflect`, which needs the `SPV_GOOGLE_hlsl_functionality1` extension.
    - Built-ins (e.g. `SV_VertexID`) are skipped.
    - The new `InputSignatureElement::nLocation` keeps the location, since Vulkan matches vertex attributes by location (`~0u` on D3D).
- **`Sampler::nSamplerIndex`** (new): the index into the base interface's texture/sampler state slots (`< MAX_NUM_PSAMPLERS`), separate from the binding slots `nSamplerSlot`/`nTextureSlot`.
  - On D3D it's `s#`, as before.
  - SPIR-V binding numbers are shared by all resources of a stage and can exceed 16, so there it's the sampler's position in binding order.
  - `GetConstantRegisterIndex()` and the renderer's texture, sRGB, mip filter and sampler lookups (`RendererNVRHI.cpp`) use the index. The binding set items use the slots.
- **Development check, `S3D_NVRHI_CHECK_SPIRV_REFLECTION`** (off by default). When enabled, every DXBC/DXIL shader is compiled to SPIR-V as well, and `CheckSPIRVReflection()` prints with `S3D_DBGPRINT` how the SPIR-V tables compare with the D3D ones.
  - **What it compares:**
    - constants by name: type, rows, columns, elements, members, SM3 register count, constant buffer name and size, and every repack entry;
    - samplers by name: type and dimension;
    - vertex inputs by semantic: order, component count and type.
  - **Expected differences, only counted:**
    - DXBC/DXIL drop unused constant buffers, which SPIR-V keeps at `-Od` (Debug), e.g. the `Utils.hlsli` ones in `DepthPass.hlsl`; harmless, they get bound like the others, and `-O3` removes them too;
    - SPIR-V drops unused vertex shader inputs, which DXBC/DXIL keep in the signature. The full-screen vertex shaders had such an input, which was removed (see "Unused TEXCOORD input removed from the full-screen vertex shaders"); Vulkan would allow vertex attributes the shader doesn't read anyway.

### Testing

- With the check enabled, Debug runs on D3D12 and D3D11: **all 58 entry points match**.
  - Expected differences: `DepthPass.hlsl` (vertex and pixel shader) has 3 and 4 unused constant buffers in the Debug SPIR-V. A first run also reported an unused input in 18 vertex shaders, which were fixed in the previous section.
  - The first run found two real issues: the `MatrixStride` of arrays of matrices, and the struct column count. Both are fixed.
  - No asserts, no debug layer or NVRHI validation messages.
- Debug, Profile and Release x64 build (check disabled).
- Profile D3D12 smoke test: no errors. The D3D renderers are otherwise unaffected: on D3D, the sampler index equals the `s#` slot as before.
- Not testable yet: running SPIR-V shaders, which needs the Vulkan backend (step 5).

---

## NVRHI Vulkan backend: bring-up

```
Add the NVRHI Vulkan backend (bring-up)

Step 5a of the Vulkan plan: RendererNVRHIVulkan renders the full frame
on Vulkan, matching D3D11/D3D12, with no validation errors in Debug.

The renderer is platform agnostic: loading the Vulkan loader, the
window's surface, its size and the display modes go through a small
platform interface, implemented for Windows in the Windows project, so
that another platform only has to add its own implementation.

It loads the Vulkan loader at runtime, creates the instance (with the
vendored validation layer in Debug), a Vulkan 1.3 device (timeline
semaphores and dynamic rendering for NVRHI, scalar block layouts for
the shaders' D3D constant buffer packing), the NVRHI device and a swap
chain with sRGB views. Frames are paced with event queries, acquire and
present semaphores are attached to the frame's submission, and the
swap chain is recreated on resize and when it's out of date.

Shared changes: per-stage descriptor sets for SPIR-V binding layouts,
vertex attributes matched by shader input location on Vulkan, the
upload mutex also serializes presentation and waits for idle (Vulkan
queues aren't thread safe), Vulkan volatile constant buffers grow their
version count as needed, the pixel format caps loop moved from the DXGI
code to RendererNVRHI, and WaitForBackBuffer() can skip a frame.

GPU timings and device-lost recovery come in the next steps.
```

Step 5a of the Vulkan backend plan (see "Current state").

### `RendererNVRHIVulkan` (new `RendererNVRHIVulkan.cpp`, rewritten stub header)

Derives from `RendererNVRHI` directly (there's no DXGI).

- **Platform split:**
  - `RendererNVRHIVulkan.{h,cpp}` are platform agnostic, and in `Synesthesia3D.vcxitems`. They contain no Win32 calls, and the file isn't compiled with a `VK_USE_PLATFORM_*` define.
  - What Vulkan leaves to the platform goes through the new interface `VulkanPlatformNVRHI` (`VulkanPlatformNVRHI.h`, also in the `.vcxitems`), created in `Initialize()` with the window handle:
    - `AddValidationLayerPath()`;
    - `LoadVulkanLibrary()`, which returns `vkGetInstanceProcAddr`;
    - `GetSurfaceExtensionName()` and `CreateSurface()`;
    - `GetWindowSize()`;
    - `GetDisplayModes()`.
  - The Windows implementation is the new `VulkanPlatformNVRHIWin.{h,cpp}`, in `Synesthesia3D_win.vcxproj`. It's the only file compiled with `VK_USE_PLATFORM_WIN32_KHR`, and it defines `VulkanPlatformNVRHI::Create()`.
  - A Linux port would add e.g. a `VulkanPlatformNVRHILinux` (`libvulkan.so.1`, `VK_KHR_xlib_surface`/`VK_KHR_wayland_surface`) to its platform project.
  - The platform object is destroyed last, after `vkDestroyInstance()`, since it unloads the loader.
- **Loading Vulkan:**
  - The platform loads the loader (on Windows, `vulkan-1.dll` with `LoadLibrary()`), and the functions the renderer uses are loaded through `vkGetInstanceProcAddr`/`vkGetDeviceProcAddr`.
  - They're listed in three X-macro lists (global, instance, device functions), and the file is compiled with `VK_NO_PROTOTYPES`, so the code can't accidentally call an unloaded prototype.
  - NVRHI's DLL loads its own dispatcher (`vk::detail::DynamicLoader`).
  - The headers come from NVRHI's `thirdparty/Vulkan-Headers`.
- **Instance:**
  - `VK_KHR_surface` and the platform's surface extension (`VK_KHR_win32_surface`), plus `VK_EXT_debug_utils` when available (NVRHI uses it for markers).
  - In Debug, the vendored validation layer (on Windows, `VK_ADD_LAYER_PATH` = `<exe dir>\VulkanLayers`) and a debug messenger. It prints warnings and errors with `S3D_DBGPRINT` and asserts on errors, like the D3D debug layers. It also has an ignore list (`IgnoredMessageIds`) with one entry, `Undefined-Value-ShaderOutputNotConsumed-DynamicRendering`: the depth-only passes' pixel shaders output colour without a colour attachment, the same case as the D3D12 deny list entry.
- **Surface:** created by the platform right after the instance, before the physical device is selected.
- **Physical device:**
  - Required: Vulkan 1.3; `timelineSemaphore` and `dynamicRendering` (NVRHI); `scalarBlockLayout`; `VK_KHR_swapchain`; a graphics queue family which can present to the surface (`vkGetPhysicalDeviceSurfaceSupportKHR()`, rather than a platform specific query).
  - Discrete GPUs are preferred.
  - Found during testing:
    - **`scalarBlockLayout`:** with `-fvk-use-dx-layout`, a constant buffer member can sit in the unused part of the previous array's last 16 byte register (e.g. `UtilsParams.RenderTargetInvSize` at offset 248, after `PoissonDisk[16]` of `float2`), which only scalar block layouts allow. Without it, `vkCreateShaderModule()` fails validation ("overlaps previous member").
    - **Dynamic rendering:** NVRHI renders without render pass objects (`vkCmdBeginRendering`), so Vulkan 1.2 wasn't enough.
- **Device:**
  - One graphics queue.
  - Optional core features enabled where supported: anisotropy, BC compression (DDS textures), wireframe, depth bias clamp, depth clamp, independent blend, cube arrays.
  - `VK_KHR_swapchain_mutable_format` when available.
  - The NVRHI device (`nvrhi::vulkan::createDevice()`, wrapped by the NVRHI validation layer in Debug). The unwrapped device is kept as `m_pVulkanDevice`, for the Vulkan specific semaphore functions.
- **Swap chain:**
  - The surface's `currentExtent` (on Windows, the window's size; 0x0 while minimized, in which case no swap chain is created).
  - Format: `RGBA8_UNORM` if the surface supports it, else `BGRA8_UNORM` (`GetBackBufferFormat()` follows).
  - Present mode: FIFO with vsync; otherwise IMMEDIATE (tearing, like DXGI's allow tearing), else MAILBOX.
  - 3 images.
  - Created with `VK_SWAPCHAIN_CREATE_MUTABLE_FORMAT_BIT_KHR` and a format list (UNORM + sRGB), so that the sRGB framebuffers are sRGB views of the images, like on D3D11/D3D12.
  - NVRHI texture handles via `createHandleForNativeTexture(VK_Image)`, with the same desc as the DXGI back buffers (initial state Present, kept), and linear + sRGB framebuffers per image.
  - Recreated by `ApplyDisplayMode()` (window size, vsync), and when acquisition or presentation reports `VK_ERROR_OUT_OF_DATE_KHR`/`VK_SUBOPTIMAL_KHR`. (Later correction: a vsync change on its own doesn't reach `ApplyDisplayMode()`; fixed in "Fixes found by comparing with Donut".)
  - Exclusive fullscreen requests stay windowed (with a warning).
- **Frame flow:**
  - `WaitForBackBuffer()`:
    - waits for the event query of the frame submitted `MaxFramesInFlight` (3) frames ago;
    - recreates an out-of-date swap chain;
    - acquires the next image with a rotating acquire semaphore (one more than there are images).
  - `OnFrameSubmitting()` (new hook, see below): the frame's command list waits for the acquire semaphore and signals the image's present semaphore (NVRHI's `queueWaitForSemaphore()`/`queueSignalSemaphore()` attach to the next submission).
  - `SwapBuffers()`: `vkQueuePresentKHR()` under the queue lock, then an event query for frame pacing, then garbage collection.
- **Caps:**
  - `QueryFormatSupport()`: `vkGetPhysicalDeviceFormatProperties()` (sampled, colour attachment, depth-stencil attachment) and `vkGetPhysicalDeviceImageFormatProperties()` per texture type (1D, 2D, 3D, cube compatible 2D).
  - Display modes from the platform (Vulkan doesn't enumerate desktop display modes). On Windows: `EnumDisplaySettings()` on the primary display, 32 bit only, deduplicated.
  - The render target count from `maxColorAttachments`.

### Shared changes (`RendererNVRHI`, `ShaderProgramNVRHI`, `VertexFormatNVRHI`, DXGI)

- **Descriptor sets:** on SPIR-V, the program binding layouts use `setRegisterSpaceAndDescriptorSet()` (VS 0, PS 1, matching `-auto-binding-space`) and binding offsets of 0 (the slots are SPIR-V binding numbers). NVRHI handles a missing VS layout (hole at set 0).
- **Mip generation shader:** `[[vk::binding(0, 1)]]`/`[[vk::binding(1, 1)]]` under `#ifdef __spirv__`, because `register(t0)` and `register(s0)` would both be binding 0 in SPIR-V. Its layout uses set 1 and offsets 0 on Vulkan, and `GetMipGenSamplerSlot()` (s0 on D3D, binding 1 on SPIR-V).
- **Vertex inputs:** `VertexFormatNVRHI::CreateInputLayoutByLocation()`, used for SPIR-V.
  - Vulkan matches attributes by location, and NVRHI assigns locations in attribute order. So the input layout has one attribute per shader input, in location order: the vertex format's attribute with the same semantic and index, or a dummy from the zero buffer (also for gaps between locations).
  - Attributes the shader doesn't read are left out (they would shift the locations).
- **Queue lock:** `m_tUploadMutex` now documents that it serializes every queue use. The new `WaitForGPUIdle()` (used instead of `waitForIdle()` in `ReleaseDeviceObjects()` and the DXGI `ReleaseRenderTargets()`) takes it, and Vulkan presents with it.
- **Volatile constant buffer versions:**
  - NVRHI's Vulkan volatile buffers have `maxVersions` versions. Each write takes one, and it's only reused once the GPU has finished the command list.
  - The first run reported "maxVersions = 64, which is insufficient" for `FrameResourceTable`, `CSMResourceTable`, `UtilsResourceTable` and `DepthPassResourceTable`, which are rewritten for every draw of the shadow/depth passes.
  - The fix: `RendererNVRHI::WriteConstantBuffer()` counts each buffer's writes per frame, and when *writes × (frames in flight + 1)* exceeds the buffer's versions, recreates it with more (at least double). That only affects the following draws, since the earlier binding sets keep the old buffer.
  - Supporting changes:
    - `ShaderProgramNVRHI::ConstantBuffer` has the new `nMaxVersions`/`nWritesThisFrame`/`nWritesFrame` fields;
    - buffer creation moved to `ShaderProgramNVRHI::CreateConstantBufferObject()`;
    - the new virtual `GetMaxFramesInFlight()` returns 0 on D3D, where volatile buffers have no version limit.
- **Frame submission hook:** the new virtual `OnFrameSubmitting()` is called in `EndFrame()` right before the frame's `executeCommandList()`, with the queue lock held, so that no other submission can take the semaphores.
- **`WaitForBackBuffer()`** now returns whether there is a back buffer to render to, and `BeginFrame()` skips the frame otherwise.
  - On Vulkan, it fails when the swap chain can't be recreated (e.g. the window is being destroyed).
  - Found during testing: the frames after closing the window asserted on a null framebuffer.
  - D3D12 always returns true.
- **Format caps refactor:**
  - The pixel format/usage/texture type loop moved from `RendererNVRHIDXGI::CheckDeviceCaps()` to `RendererNVRHI::CheckDeviceCaps()`, so that Vulkan shares it. The `FormatSupport` flags moved along, and it prints the number of combinations.
  - The new pure virtual `QueryFormatSupport(nvrhi::Format)`:
    - the DXGI implementation keeps the old logic (depth formats: target support of `D24_UNORM_S8_UINT`, sampling support of the `R24_UNORM_X8_TYPELESS` view);
    - the D3D11/D3D12 hooks are now called `QueryFormatSupportDXGI(DXGI_FORMAT)`.
  - The results are unchanged: 314 combinations on D3D11 and D3D12 (Vulkan: 290).

### Build changes

- `Base/ResourceData.h`: `ENABLE_NVRHI_VULKAN (1)`. As for D3D11, it's a feature flag only, without effect on D3D9.
- `Synesthesia3D.vcxitems` (+ `.filters`): `RendererNVRHIVulkan.cpp` and `VulkanPlatformNVRHI.h` (the header `RendererNVRHIVulkan.h` was already there).
- `Synesthesia3D_win.vcxproj` (+ `.filters`): `VulkanPlatformNVRHIWin.{h,cpp}`, and `External\NVRHI\thirdparty\Vulkan-Headers\include` in the include path of all configurations.

### Testing

- Debug, Profile and Release x64 build.
- **Vulkan Debug** (harness, with a resize):
  - no validation layer messages (after the fixes above), no NVRHI messages, no asserts;
  - loading takes ~3 s;
  - VLD reports 5 OS COM leaks (`ole32`/`combase`), with no crash on exit.
- **Visual comparison** with the frame-comparison setup:
  - In `AppResources.cpp`, temporarily: camera and light animation off, fog speed 0, sRGB color correction off (restored afterwards).
  - Release builds (no profiler overlay), full frame, maximum channel difference per pixel:

    | | Mean | Pixels > 4 | Pixels > 16 |
    |---|---|---|---|
    | D3D11 vs D3D12 | 1.14 | 0.11% | 0.001% |
    | Vulkan vs D3D12 | 0.52 | 0.24% | 0.004% |
    | Vulkan vs D3D11 | 1.22 | 0.33% | 0.008% |

  - Before the fog speed was set to 0, Vulkan differed in 6% of the pixels. That came from the time-dependent fog, because the load times (and so the time of the screenshot) differ.
- **Regression:** Debug D3D12 and D3D11 (with resizes): no debug layer, GPU-based validation or NVRHI validation messages.
- **After the platform split:** Debug, Profile and Release rebuilt. Vulkan Debug (with a resize) gave the same results as above (no validation messages, same 5 VLD leaks, clean exit, same image), and so did a D3D12 Debug run.
- **Not tested yet:** GPU timings (5b), device loss (5c), RenderDoc captures of Vulkan.

---

## NVRHI Vulkan backend: GPU timings

```
Add GPU timings to the NVRHI Vulkan backend

Step 5b of the Vulkan plan: the profiler shows GPU times and the GPU
timeline on Vulkan, like on D3D11 and D3D12.

Timestamps are written into a Vulkan query pool from the frame's
command list. Each frame's queries are reset at the start of the frame,
and the results are read back on the CPU once the frame is done,
because NVRHI may still be rendering when the frame's timestamps would
otherwise be copied on the GPU. GPU times match D3D12 closely.
```

Step 5b of the Vulkan backend plan (see "Current state").

### `RendererNVRHIVulkan::GPUTimestampQueriesVulkan` (in `RendererNVRHIVulkan.cpp`)

The `GPUTimestampQueriesNVRHI` implementation for Vulkan, a private nested class of the renderer (so that it can use the renderer's loaded Vulkan functions).

- **Query pool:** `VK_QUERY_TYPE_TIMESTAMP`, 4 frame slots (`MaxFramesInFlight` + 1) × 512 timestamps, like D3D12.
- **`BeginFrame()`:** `vkCmdResetQueryPool()` on the frame slot's queries, in the native command buffer (`getNativeObject(VK_CommandBuffer)`). Vulkan queries must be reset before they're written, and the reset isn't allowed inside a rendering scope. The profiler calls `BeginFrame()` right after the frame command list is opened, before any rendering.
- **`WriteTimestamp()`:** `vkCmdWriteTimestamp()` at `VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT` (like D3D12 timestamps and NVRHI's own timer queries). It's allowed inside rendering scopes, so unlike NVRHI's timer queries, it doesn't end NVRHI's current rendering scope.
- **No GPU resolve:**
  - `vkCmdCopyQueryPoolResults()` isn't allowed inside a rendering scope, and NVRHI ends its scopes lazily (at the next state change, copy or `close()`), so at `IssueDisjointQueryEnd()` time a scope may still be open.
  - So `Resolve()` only remembers the slot and its timestamp count.
  - `GetTimestamps()` reads the results with `vkGetQueryPoolResults()` (64 bit, with availability). Timestamps that weren't written read as 0; they belong to markers that weren't popped in the frame they were pushed in, which the profiler discards anyway.
  - `VK_ERROR_DEVICE_LOST` returns nullptr, so the frame's results are discarded.
- **Frame completion:** `SignalFrameSubmitted()` sets an NVRHI event query (one per frame slot, reused). It completes with the queue's last submission: the frame's command list, or a later upload, which only delays the results. `IsFrameComplete()` polls it.
- **Frequency:** 10⁹ / `VkPhysicalDeviceLimits::timestampPeriod` (nanoseconds per tick; 1 on the RTX 3090).
- **Lifetime:** created at the end of `CreateDevice()` if the graphics queue family has `timestampValidBits > 0`, otherwise GPU profiling is disabled with a warning. Destroyed first in `DestroyDevice()`, while the GPU is idle.
- **Not handled:** the wrap-around of timestamps with fewer than 64 valid bits (see "Known limitations / TODO").

New device functions in the X-macro list: `vkCreateQueryPool`, `vkDestroyQueryPool`, `vkCmdResetQueryPool`, `vkCmdWriteTimestamp`, `vkGetQueryPoolResults`.

### Testing

- Debug, Profile and Release x64 build.
- **Vulkan Debug** (harness, with a resize): no validation layer or NVRHI messages, the same 5 VLD leaks as before (Vulkan loader, `ole32`), clean exit.
- **Vulkan Profile:** GPU times and the GPU timeline are shown, with no gaps. Compared with a D3D12 Profile run under the same harness timing (animated camera, 1440p, averages from the overlay):

  | | Vulkan | D3D12 |
  |---|---|---|
  | Frame (GPU) | 5.98 ms | 6.18 ms |
  | G-Buffer | 0.39 ms | 0.38 ms |
  | Lighting | 4.03 ms | 4.30 ms |
  | Screen Space Reflection | 1.77 ms | 1.93 ms |
  | Indirect Light | 0.80 ms | 0.99 ms |
  | Post-Processing | 1.12 ms | 1.08 ms |

---

## Fix Vulkan rendering stopping after minimizing the window

```
Fix Vulkan rendering stopping after minimizing the window

On Vulkan, the window stayed blank after being minimized and restored.
A minimized window can't have a swap chain, and the failed attempt to
recreate it left the renderer without one, so it never tried again.

Keep the current swap chain while the window is minimized, and recreate
it once the window is restored. Render targets sized relative to the
back buffer now also follow a swap chain recreated at a new window size.
The debug harness can now minimize and restore the window.
```

A bug in "NVRHI Vulkan backend: bring-up", found while preparing step 5c (device-lost recovery has to deal with the same missing swap chain).

### Cause

- Minimizing the window makes the swap chain out of date (acquire or present returns `VK_ERROR_OUT_OF_DATE_KHR`/`VK_SUBOPTIMAL_KHR`).
- `WaitForBackBuffer()` then released the swap chain resources (framebuffers, image handles, semaphores) and called `CreateSwapChain()`. That fails while the window is minimized, because the surface's `currentExtent` is 0×0, and it returned without a message.
- From then on, `RendererNVRHI::BeginFrame()` returned false at its "no back buffer" check (`GetBackBufferFramebuffer()` is null), before `WaitForBackBuffer()`, the only place that would have recreated the swap chain. Restoring the window didn't help: the client's `SetDisplayResolution()` to the same size is a no-op.
- D3D11/D3D12 aren't affected (DXGI swap chains survive minimizing).

### Fix (`RendererNVRHIVulkan`)

- **New `RecreateSwapChain()`:** if the surface has no area (minimized window) and there's a swap chain, it keeps the current one and its framebuffers, marks it out of date and returns false. Otherwise it releases the swap chain resources and calls `CreateSwapChain()`, as before. `BeginFrame()` then keeps calling `WaitForBackBuffer()`, which skips frames while the window is minimized and recreates the swap chain once it's restored.
- **New `RecreateOutOfDateSwapChain()`:** `RecreateSwapChain()` at the window's size, used by `WaitForBackBuffer()` (out-of-date flag, and `VK_ERROR_OUT_OF_DATE_KHR` from acquisition).
  - If the size changed, it calls `RebindDynamicRenderTargets()`, like `RendererNVRHI::ChangeDisplayMode()`.
  - Without that, render targets sized relative to the back buffer kept their old size whenever the swap chain followed a window size change before the client's `SetDisplayResolution()`. That call then didn't rebind them either, because the back buffers already had the requested size. Not observed in testing: in the resize test, `ApplyDisplayMode()` came first.
- `ApplyDisplayMode()` uses `RecreateSwapChain()` too. While the window is minimized, it returns false, and the swap chain is recreated by `WaitForBackBuffer()` once the window is restored.

### Debug harness

- New `-MinimizeSeconds N` option (`run.ps1`, `DebugHarness.cs`): minimizes the window after N seconds, and restores it (and brings it to the foreground) 3 s later. The README lists it.

### Testing

- Debug, Profile and Release x64 build.
- **Minimize test** (`-MinimizeSeconds`, screenshot ~7 s after the restore):
  - Before the fix: Vulkan Debug and Profile screenshots blank (white, mean 255), no swap chain message after the minimize. D3D12 Profile rendered normally (mean 16).
  - After the fix: Vulkan Debug and Profile render normally (mean 11 and 14; the scene is animated), the swap chain is recreated right at the restore ("swap chain 3440x1440" at 23.09 s), GPU timings continue. Debug: no validation messages, the usual 5 VLD leaks, clean exit.
- **Vulkan Debug resize test:** unchanged (swap chain recreated at 3456×1408 and 1296×759, no validation messages, clean exit).

---

## NVRHI Vulkan backend: device-lost recovery

```
Recover from device loss on the NVRHI Vulkan backend

Step 5c of the Vulkan plan: after a GPU hang or driver reset, the
Vulkan backend recreates its device and all GPU resources and keeps
rendering, like the D3D11 and D3D12 backends.

NVRHI's Vulkan backend throws exceptions from some calls once the
device is lost, so the backend detects the loss and waits for the GPU
through Vulkan directly, and skips NVRHI's cleanup on a lost device.
The Vulkan instance and window surface are kept; the device, swap chain
and all GPU objects are recreated from their CPU side copies.

After a real GPU reset, the process often crashes when it exits, inside
NVIDIA's driver. A minimal Vulkan program crashes the same way, so it's
a driver bug; rendering itself recovers correctly. The debug harness
now also logs C++ exceptions.
```

Step 5c of the Vulkan backend plan (see "Current state").

### Background: NVRHI on a lost device

- NVRHI's Vulkan backend uses `vulkan.hpp` with exceptions. It only catches `vk::DeviceLostError` in `Queue::submit()` (where it reports "Device Removed!" as an error message) and in `waitForIdle()`.
- These throw on a lost device, because they read the queue's timeline semaphore (`getSemaphoreCounterValue()`, `waitSemaphores()`):
  - `pollEventQuery()` and `waitEventQuery()`;
  - `runGarbageCollection()`;
  - the upload manager when it needs a new chunk (`writeBuffer()`/`writeTexture()` → `queueGetCompletedInstance()`).
- The objects of NVRHI's Vulkan backend reference their device's context without a reference count (`const VulkanContext& m_Context`), so all of them must be released before the NVRHI device. As on D3D, `ReleaseGPUResources()` does that.

### `RendererNVRHIVulkan`

- **Detection** (`IsDeviceLost()`, now public in `RendererNVRHI`, see below):
  - `VK_ERROR_DEVICE_LOST` from our own Vulkan calls is recorded (`OnDeviceLost()`, which prints the call once): `vkAcquireNextImageKHR()`, `vkQueuePresentKHR()`, `vkWaitSemaphores()` (frame pacing) and `vkGetQueryPoolResults()` (GPU timestamps).
  - Like DXGI's `GetDeviceRemovedReason()`, it also queries the graphics queue's timeline semaphore (`vkGetSemaphoreCounterValue()` on `getQueueSemaphore(Graphics)`) through the C API, which returns `VK_ERROR_DEVICE_LOST` instead of throwing.
  - A pending recreation (`m_bDeviceRecreationPending`) counts as lost, so a failed attempt is retried.
- **No NVRHI calls that throw:**
  - Frame pacing waits on NVRHI's submission IDs instead of event queries:
    - `RendererNVRHI::EndFrame()` keeps the frame's submission ID (`GetLastFrameSubmissionID()`), and `SwapBuffers()` queues it.
    - `WaitForBackBuffer()` waits for the frame submitted `MaxFramesInFlight` frames ago with `vkWaitSemaphores()` on the queue semaphore, in 100 ms steps, checking `IsDeviceLost()` between steps.
    - On a lost device, the frame is skipped and the next `BeginFrame()` recreates the device.
    - `m_FrameQueryPool` is gone.
  - GPU timestamps (`GPUTimestampQueriesVulkan`) use the same submission IDs instead of event queries: `IsFrameComplete()` compares the semaphore value, and `GetTimestamps()` returns nullptr on a lost device (the frame's results are discarded).
  - Garbage collection goes through the new `RendererNVRHI::RunGarbageCollection()` (see below).
  - The upload manager path can't be avoided (constant buffer writes during the frame). It didn't throw in any test: the loss was detected in `WaitForBackBuffer()` or by the timestamp readback before a frame was recorded on the lost device.
- **Recovery** (`RecreateDevice()`, called by `RendererNVRHI::BeginFrame()`):
  1. `ReleaseGPUResources()`, `DestroySwapChain()` and the new `DestroyLogicalDevice()` (GPU timestamps, NVRHI device, `vkDestroyDevice()`). `DestroyDevice()` now calls it, then destroys the surface, the messenger and the instance.
  2. The physical device is selected again (it may have changed, e.g. after a driver update), and the device is created as at startup.
  3. The swap chain is created at the window's size. If that fails (e.g. the window is minimized), recreation returns false and is retried at the next frame, without recreating the device again (only the swap chain is missing).
  4. `RecreateGPUResources()`.
  - The instance, the surface, the debug messenger and the Vulkan loader are kept.
- **Validation messages:** the debug messenger callback no longer asserts on errors once the device is lost (`pUserData` is the renderer).
- `ReleaseSwapChainResources()` doesn't wait for idle on a lost device.

### Shared changes (`RendererNVRHI`)

- `IsDeviceLost()` moved from protected to public, so that the message callbacks can tolerate errors on a lost device. `DefaultMessageCallback` no longer asserts on errors when the renderer reports a lost device (NVRHI's "Device Removed!").
- New `RunGarbageCollection()`: skipped while the device is lost, and catches `std::exception` (the device can still be lost during the call). Used by `ReleaseDeviceObjects()`, `ExecuteCommands()` and the Vulkan backend. The DXGI `SwapBuffers()` still calls NVRHI directly (NVRHI's D3D backends don't throw).
- `EndFrame()` keeps the frame command list's submission ID (`GetLastFrameSubmissionID()`, reset to 0 with the device objects).

### Debug harness

- C++ exceptions (`0xE06D7363`) are now logged with their call stacks (the first 20 first-chance ones), instead of being passed on silently.
- That showed that the only exceptions after a TDR are NVRHI's caught "Device Removed!" one, and DXC's internal ones while the internal shaders are recompiled.

### Testing

- Debug, Profile and Release x64 build.
- **Regression** (no device loss):
  - Vulkan Debug with a resize and a minimize/restore: no validation messages, the usual 5 VLD leaks, clean exit.
  - Vulkan Profile: GPU timings.
  - D3D12 Debug.
- **Real TDRs** (`dxcap -forcetdr`, with the owner's OK, ~25 s into each run):
  - **Vulkan Debug** (3 runs): the loss was detected 2–4 s after the TDR, by `vkWaitSemaphores()` or `vkGetQueryPoolResults()`. Recreation took 0.3–0.8 s. No validation layer messages, no asserts. The screenshot 15–30 s later shows the correct frame, UI and GPU timings.
  - **Vulkan Profile** (many runs, some with temporary `S3D_DBGPRINT` output in Profile for diagnosis): recovered every time, with correct rendering and GPU timings afterwards.
  - **Exit crash:** most Profile runs and 1 of the 3 Debug runs then crashed at exit (see below).
  - A simulated device loss (a temporary trigger that marked the device as lost, without a TDR) recovered and exited cleanly.
- **Not tested:** a device loss while resources are loading (not supported, as on D3D), a driver update while running, other GPU vendors.

### Exit crash after a TDR (NVIDIA driver bug)

- **Symptom:** after a TDR, the process crashes when it exits (after `main()` returns), with an access violation in the `DLL_PROCESS_DETACH` code of a DLL.
  - The DLL varies between runs: `nvgpucomp64.dll` (most often), `nvapi64_impl.dll`, `nvppex.dll`, `dxcompiler.dll`, and OBS Studio's injected `graphics-hook64.dll`.
  - The faulting code jumps through a pointer that is no longer valid.
  - Driver: 610.88 (32.0.16.1088, 2026-07-22), RTX 3090.
- **Investigation**, in order:
  1. D3D12 Profile with a TDR exits cleanly, so it's specific to Vulkan.
  2. No unhandled C++ exceptions (see the harness change above).
  3. With the OBS Vulkan layer (an implicit layer, always on) disabled through `DISABLE_VULKAN_OBS_CAPTURE=1`: still crashes.
  4. Without recovery (the lost device is only destroyed at exit): still crashes.
  5. Full PageHeap for the executable, with a TDR: no corrupting write caught, and no crash in that run.
  6. Keeping the driver loaded. The Vulkan loader unloads the ICD (`nvoglv64.dll`) when the last instance is destroyed. Neither skipping `vkDestroyInstance()` and `FreeLibrary()` at exit, nor only skipping `FreeLibrary()`, avoided the crash: 4 of 7 runs with the former still crashed, against 6 of 7 without.
  7. **Minimal standalone repro** (a small Vulkan console program, outside the repository):
     - device + empty submissions until `VK_ERROR_DEVICE_LOST`, then a full teardown: 3 of 3 clean exits;
     - plus compute pipelines and dispatches: 6 of 6 clean;
     - plus a window, surface and swap chain (acquire, clear, present): **2 of 3 crashed at exit**, in `nvgpucomp64.dll` and in unmapped code;
     - the same without any teardown (returning from `main()` right after the loss): still 1 of 3 crashed.
- **Conclusion:**
  - It's a bug in the NVIDIA driver, triggered by a device loss in a process with a Vulkan swap chain.
  - Application code can't avoid it, other than by not unloading DLLs at all (e.g. `TerminateProcess()`), which is the application's decision.
  - Nothing in the renderer works around it; recovery itself works.
- **Driver 621.47** (32.0.16.2147, 2026-11-28, clean install): rarer, but not fixed, and the driver has new TDR failures of its own.
  - App, Vulkan Profile with a TDR, 10 runs:
    - 9 recovered with correct rendering;
    - 2 of those crashed at exit (`nvgpucomp64.dll`, `nvapi64_impl.dll`);
    - 1 run crashed ~1.4 s after the loss: a thread's exit cleanup freed invalid memory (`RtlFreeHeap` under `LdrShutdownThread`), most likely a driver thread torn down with the lost device.
  - Standalone repro, 11 runs:
    - 5 clean;
    - 5 crashed inside the driver during the TDR itself (`nvoglv64.dll`, under `DrvPresentBuffers`, before any `VK_ERROR_DEVICE_LOST`);
    - 1 crashed in `nvoglv64.dll` during the by-the-book teardown of the lost device.
- **Online research:** no public report of exactly this case was found.
  - Related reports exist of NVIDIA driver problems when the Vulkan loader unloads the driver after `vkDestroyInstance()`, on Linux: a file descriptor leak (NVIDIA bug 6446591), avoided with the loader's `VK_LOADER_DISABLE_DYNAMIC_LIBRARY_UNLOADING=1`, and a hang at exit, not avoided by it.
  - The same idea (keep the driver loaded) didn't help here (step 6). The loader variable is read once, when the loader initializes, so it couldn't have been enabled only after a device loss anyway.
  - Other crashes at exit were traced to NVIDIA components that weren't shut down: the Optimus layer (gpt4all/Kompute) and NGX/DLSS in UE5. Neither is used here.

---

## Survive a device removal during resource loading and startup

```
Survive a device removal during resource loading and startup

A device removal (e.g. a GPU hang) while the worker threads were still
loading resources crashed the application: resource creation failed,
and the textures that failed were then uploaded into anyway. A GPU
reset while the device was being created at startup crashed too.

Resources whose creation fails on a removed device now stay unbound,
uploads are skipped while the device is removed, and the first frame
after loading recreates the device and all resources from their CPU
side copies. At startup, device creation is retried while the GPU is
being reset. This also fixes recovery on D3D11/D3D12, which stopped
the uploads during the recreation itself.
```

### Background

- The worker threads load and create resources (`GITechDemo::LoadResources()`), while the main loop doesn't render: it only starts calling `BeginFrame()` once all loading threads are done. So a removal during loading is only detected, and the device recreated, at the first frame after loading.
- Until then, the workers keep creating resources on the removed device.

### Testing method

- **Simulated removal:** a temporary trigger in `RendererNVRHI::ExecuteCommands()`, removed before committing, called `ID3D12Device5::RemoveDevice()` at the Nth upload from a worker thread (N from the `S3D_TEST_REMOVE_AT_UPLOAD` environment variable).
  - Loading makes 150–250 worker uploads (N = 250 never triggered).
  - Tested with N = 5, 20, 40, 80 and 150, in Debug and Profile.
- **Real TDRs** (`dxcap -forcetdr`, with the owner's OK), timed relative to the app process start.
  - `dxcap` takes 1–6 s to reset the GPU.
  - The window appears after loading, 8–10 s after process start under the harness, so most TDRs hit loading or device creation.
- **Startup retry:** a temporary environment variable made the first `CreateDevice()` attempt count as failed (removed before committing).

### Found and fixed

1. **Crash on failed texture creation:** `TextureNVRHI::Bind()` asserted on the null `createTexture()` result and then uploaded the mips into it anyway, which crashed inside NVRHI.
   - Now it returns without uploading, and the texture stays unbound. `RecreateGPUResources()` (`ResourceManager::BindAll()`) creates and uploads it when the device is recreated.
   - `UploadMip()` also checks for a texture.
   - The buffers (`VertexBufferNVRHI`, `IndexBufferNVRHI`) already skipped their upload without a buffer.
2. **Asserts on failed creation:** the asserts after creating textures, buffers, shaders, constant buffers and binding layouts now tolerate failures while the device is lost (`IsDeviceLost()`). In the first test, 26 assert dialogs fired.
3. **Crash on uploads to a removed device:** NVRHI's D3D12 uploads copy the data into upload buffers mapped before the removal. After `RemoveDevice()`, that memory isn't accessible anymore, so the copy crashed in NVRHI (`writeTexture()`).
   - `RendererNVRHI::ExecuteCommands()`, through which every resource upload goes, now records nothing while the device is lost.
   - Nothing is lost: the CPU side copies are uploaded again when the device is recreated.
4. **Recovery uploaded nothing (black frame):** with 3, `RendererNVRHIDXGI::RecreateDevice()` skipped its own uploads.
   - It only cleared `m_bDeviceRecreationPending` after `RecreateGPUResources()`, so `IsDeviceLost()` was still true while all resources were being re-uploaded. Every resource came back empty: the frame (UI included) was black, at ~650 fps.
   - The flag is now cleared once the device and swap chain exist again, before `RecreateGPUResources()`. The Vulkan backend already did that.
   - This would have affected every D3D11/D3D12 recovery with fix 3, not just recovery during loading.
5. **Assert in `DrainGPU()` during recovery** (real TDR): `RendererNVRHID3D12::DrainGPU()`, called by `ReleaseRenderTargets()`, signalled the frame fence on the removed device's queue, which fails (`S3D_VALIDATE_HRESULT`). It now skips the fence on a lost device; a removed device has no work left. The frame events are still set, so that frame pacing can't hang.
6. **Crash when a TDR hits device creation** (real TDR, Profile): `RendererNVRHID3D12::CreateDevice()` used the command queues without checking `CreateCommandQueue()`, which fails on a device removed right after its creation (`SetName()` on a null queue). Each queue creation is now checked, and `CreateDevice()` returns false.
7. **No retry at startup:** `Initialize()` ignored `CreateDevice()` failures (later code would have used the null device).
   - The new `RendererNVRHIDXGI::CreateInitialDevice()` is used by `RendererNVRHID3D12::Initialize()` and `RendererNVRHID3D11::Initialize()`.
   - If creation fails, or the new device is already removed (a GPU reset in progress), it releases the attempt and retries, up to 20 times, 500 ms apart.
   - A failure after that asserts, as before. Recovery after startup (`RecreateDevice()`) already retried at every frame.

### Remaining gaps

- **A removal during an upload copy** on another worker thread can still crash inside NVRHI's copy. The check in `ExecuteCommands()` has already passed, and the copy writes into upload memory the removal unmapped.
  - Seen in 3 of 6 simulated runs at N = 80 and 150 (none of 5 at N ≤ 40), where `RemoveDevice()` simulates a plug-and-play stop. The simulation makes it likely: the trigger fires at an upload, while other loading threads are queued on the upload mutex, so one of them is usually mid-copy.
  - Not seen with real TDRs (16 runs, see below). A real TDR probably doesn't unmap the upload memory: real TDRs during frames, which write it continuously, never crashed either.
- **A driver crash during the reset itself:** in one real-TDR run (Debug), the NVIDIA D3D12 driver (`nvwgf2umx.dll`) crashed inside `ID3D12GraphicsCommandList::Close()`, called by `ExecuteCommands()` on a loading thread while the GPU was being reset (the device-lost check had passed just before). Same driver 621.47 as in the Vulkan investigation; nothing in the application can prevent a crash inside the driver's own call.
- Tested on D3D12 only (simulated and real removals); D3D11 shares the code paths. D3D11's startup retry was tested with the forced failure.

### Testing

- Debug, Profile and Release x64 build.
- **Simulated removal, D3D12 Debug** at N = 20 and N = 80:
  - recovered at the first frame after loading;
  - no assert dialogs;
  - no D3D12 errors besides the expected creation failures ("CreateCommittedResource call failed", "Failed to create texture", "Device Removed!");
  - the screenshot shows the correct frame, UI and GPU timings;
  - the usual VLD fault at exit.
- **Simulated removal, D3D12 Profile** at N = 5, 20, 40, 80 (×3) and 150 (×3): correct rendering after recovery. 3 of the 6 runs at N = 80 and 150 crashed (the first remaining gap).
- **Real TDRs, D3D12 Debug**, 3 runs + 3 runs after fix 5 + 4 runs aimed at startup:
  - before fix 5: 2 recovered (with the `DrainGPU()` assert), 1 driver crash (the second remaining gap);
  - after fix 5: the runs whose TDR hit loading recovered with no asserts; in the others the TDR came before device creation or after loading (no removal, or a normal runtime recovery);
  - in Debug, device creation always happened after the reset, so the startup case didn't occur there.
- **Real TDRs, D3D12 Profile:** 5 runs before fixes 6–7 (4 recovered, 1 crash in `CreateDevice()`, fix 6), then 6 runs after them: all recovered with a correct frame.
- **Startup retry** (first attempt forced to fail), D3D12 and D3D11 Debug: the retry is logged, then the device is created, with no asserts and a correct frame.
- **Regression** (no removal), Debug with a resize and a minimize/restore: D3D12, D3D11 and Vulkan, with no asserts, no debug layer errors or warnings, and correct frames.

---

## Long-run stability and alt-tab tests

```
Document long-run stability and alt-tab tests

A 10 minute run with a window resize every minute shows no memory,
GPU memory or handle growth on D3D12, D3D11 and Vulkan.

Alt-tabbing out of exclusive fullscreen and back works on D3D12 and
D3D11: the renderer waits while the application is in the background,
then enters fullscreen mode again.
```

Documentation only, no code changes.

### Long-run test

- **Method:** a throwaway PowerShell script (not in the repository) started the harness for 10.5 minutes (Profile, 1440p display), and after loading:
  - sampled every 20 s: private bytes, working set, handle and thread counts (`Get-Process`), and the process's dedicated/shared GPU memory (`\GPU Process Memory(pid_*)\*` performance counters);
  - resized the window every minute, alternating between 1296×759 and 1936×1119 (`SetWindowPos`). That recreates the swap chain and the render targets sized relative to the back buffer, and creates new pipelines and binding sets for them, exercising the caches.
- **Results** (steady values per window size, over 9 resize cycles):

  | | Private memory, small / large | GPU dedicated, small / large | Handles | Threads |
  |---|---|---|---|---|
  | D3D12 | 1742–1748 / 1870–1878 MB | 842.6 / 992.7 MB | 508–516 | 14–19 |
  | Vulkan | 1691–1698 / 1845–1959 MB | 852.5 / 1012 MB | 434–439 | 13–18 |
  | D3D11 | 1593–1603 / 1621–1823 MB | 809.2 / 935.2 MB | 508–525 | 51–57 |

  - No growth: the small-window private memory varies by a few MB from cycle to cycle without a trend, and the GPU memory returns to exactly the same values.
  - A transient peak of ~500 MB above the steady large-window value right after the switch to the small size, while the old and new render targets coexist (gone by the next sample).
  - All three runs exited cleanly.
- The thread count varies with the worker threads (resource loading and the drivers' own threads).

### Alt-tab test

- **Method:**
  - A temporary trigger in `GITechDemo::Update()` (the `S3D_FULLSCREEN_TEST` environment variable, removed before committing) turned on `RenderConfig::Window::Fullscreen` 8 s after the first update.
  - A throwaway script (not in the repository) then sent a real Alt+Tab (`keybd_event`), waited 8 s, and sent Alt+Tab again to come back. It logged the foreground window at each step.
  - The app ran under the harness, which logs the renderer's messages and display mode changes.
- **D3D12 Debug:**
  1. exclusive fullscreen entered at 2560×1440 @ 59.95 Hz;
  2. Alt+Tab away: another window became the foreground window, DXGI left fullscreen mode, and `BeginFrame()` skipped frames (fullscreen lost, and it can't be entered in the background), with no errors;
  3. Alt+Tab back: the renderer entered fullscreen again by itself (`ChangeDisplayMode()`), within 0.3 s of getting the focus back;
  - no DXGI/D3D12 errors or warnings, no asserts; the screenshot afterwards shows the correct frame, UI and GPU timings.
- **D3D11 Debug:** the same sequence and result (exclusive fullscreen hadn't been tested on D3D11 before). The screenshot afterwards shows the frame.
- **D3D12 Profile:** the same sequence ran with no crash. Profile doesn't log the renderer's messages, and the display mode didn't visibly change (fullscreen at the desktop's 2560×1440), so the Debug runs are the meaningful ones.
- **Vulkan:** fullscreen requests stay windowed (with the "not supported" warning), so Alt+Tab is a plain window focus change. That run was invalid anyway: another application had the focus when it started, so the two Alt+Tabs switched to the app and away again.


---

## Assert on unsupported texture formats and features

```
Assert on unsupported texture formats and features

Textures loaded from files keep the pixel format stored in the file,
without the format fallback that programmatically created textures
get. On Vulkan, which has no equivalent of the X8R8G8B8 format, such a
texture would silently fail to be created.

Creating a texture now reports an error and asserts if the device
doesn't support its pixel format for its texture type and usage.
Drawing with alpha testing enabled, which the NVRHI backends can't do,
now asserts too, instead of printing a warning once.

Vulkan can optionally emulate the X8R8G8B8 format with a compile time
switch, off by default. Textures and render targets then behave as if
their alpha channel was always 1, like on Direct3D.
```

### Why Vulkan reports 290 combinations instead of 314

Found by logging `QueryFormatSupport()` per pixel format on D3D12, D3D11 and Vulkan (temporary). The 24 missing combinations:

| Pixel format | D3D11/D3D12 | Vulkan | Missing |
|---|---|---|---|
| `PF_R5G6B5`, `PF_A1R5G5B5` (`B5G6R5_UNORM`, `B5G5R5A1_UNORM`) | sampled + render target | sampled only (no colour attachment support in the NVIDIA driver) | 2 formats × 4 texture types = 8 |
| `PF_X8R8G8B8` (`BGRX8_UNORM`) | everything | nothing: Vulkan has no X8 formats, and NVRHI converts `BGRX8_UNORM` to `VK_FORMAT_UNDEFINED` | 4 texture types × 4 usages = 16 |

- Vulkan also reports 3D support for `D24S8`, which adds nothing: depth-stencil combinations are 2D only.
- Programmatically created textures are fine: `Texture::ValidatePixelFormat()` (Base, at construction) replaces an unsupported format with a supported one, e.g. `PF_X8R8G8B8` with a 32 bit format with alpha.
- **Textures loaded from files** skip that: the deserialization (`ResourceSerialization.cpp`) reads the pixel format from the file. On Vulkan, a `PF_X8R8G8B8` texture file would fail to be created. None of the current data uses X8; the client's `SceneGeometryPass` allows it for diffuse textures.
- **No emulation by default:** mapping X8 to `BGRA8` on Vulkan and forcing alpha to 1 on upload is enough for sampled textures. An X8 render target, though, would then store the alpha written by shaders, unlike on D3D9/DXGI, where it's ignored; with destination alpha blending, that would differ silently. At the owner's request, unsupported formats assert, and the emulation, including render targets, is an opt-in switch (see "Optional X8 emulation on Vulkan" below).

### Change (`TextureNVRHI::Bind()`)

- Before creating the texture, it checks that the device caps (`DeviceCaps::arrSupportedPixelFormats`, see `RendererNVRHI::CheckDeviceCaps()`) list its pixel format for its texture type and usage. If not, it prints an error (format, backend, source file) and asserts.
- That covers every backend, and every texture (resources, render targets, depth buffers). The creation is still attempted, so Release builds behave as before.

### Other unsupported features

- **Alpha test** (`RenderStateNVRHI::Flush()`): drawing with `RenderState::SetAlphaTestEnabled(true)` used to print a warning once and render without alpha testing. It now prints an error (use `clip()` in the pixel shader) and asserts at every draw. Nothing calls it with `true`: the client does its alpha testing with `clip()` (`DepthPassAlphaTest.hlsl`), and `RenderState::Reset()` only disables it.
- **`RenderTarget::CopyColorBuffer()`** stays unsupported (owner's decision). It now prints an error before asserting, and the comment explains why: D3D9's version is a synchronous readback into the texture's CPU copy that can be called mid-frame. Matching that on NVRHI would mean submitting the frame command list early:
  - rewriting the volatile constant buffers in the next command list (they're tracked per frame);
  - splitting open profile markers;
  - on Vulkan, waiting for the acquired swap chain image in the first submission of the frame instead of the last.
  - The comment also names the alternative: copy to a staging texture (`copyTexture()`) and read that back (`mapStagingTexture()`).
- The other unsupported features (`VAT_SHORT2/4`, non-contiguous semantic indices, W-buffering) already asserted.

### Optional X8 emulation on Vulkan (`NVRHI_VULKAN_EMULATE_X8_FORMATS`)

The switch is at the top of `RendererNVRHIVulkan.h`, set to `(0)`. When enabled, `PF_X8R8G8B8` is stored as `BGRA8_UNORM`, with an alpha that reads as 1 like D3D9/DXGI's X8 formats:
- **Format**: `RendererNVRHI::GetTextureFormatNVRHI()` (new virtual, default: the `PixelFormatNVRHI` table) is the pixel format → NVRHI format mapping for textures, used by the device caps, texture creation and framebuffers. The Vulkan override maps X8 to `BGRA8`, so the device caps list X8 (306 combinations instead of 290) and the format check passes. The pixel format of the texture stays `PF_X8R8G8B8`.
- **Which formats are emulated**: `RendererNVRHI::IsAlphaEmulated()` (new virtual, default: none; Vulkan override: X8).
- **Uploads** (`TextureNVRHI::UploadMip()`): the X bytes are set to `0xFF` in a copy of the data.
- **Render targets**: `RenderTargetNVRHI::GetAlphaEmulatedAttachmentMask()` gives the framebuffer attachments (dummy colour buffers skipped) with an emulated alpha. `RendererNVRHI::Clear()` clears those with an alpha of 1, and `GetGraphicsPipeline()` removes alpha from their colour write mask (the mask is part of the pipeline key, since emulated and real alpha targets have the same format). The back buffer is never emulated.
- Limitation, documented at the switch: a render target that's drawn to without a clear first has an undefined alpha instead of 1.
- Off, the code compiles out except for the two default hooks and the checks that call them: `IsAlphaEmulated()` returns false, so uploads, clears and pipelines behave as before.

### Debug harness

- README: the black screenshots of a Vulkan window covering the whole display (see "Known limitations / TODO") are now documented there too, with the workaround (`-ResizeSeconds` before the screenshot). The X8 tests below hit it again in Release builds, while the owner saw correct frames on screen; Debug builds captured correctly.

### Testing

- Debug, Profile and Release x64 build.
- Debug runs on D3D12, D3D11 and Vulkan (with a resize): no format errors, no asserts (the alpha test one included), correct frames. So every texture, render target and depth buffer the client creates passes the check.
- A temporary check of the lookup: `PF_X8R8G8B8` 2D textures are reported as unsupported on Vulkan and supported on D3D12.
- X8 emulation (temporary test code, removed):
  - A 4×4 X8 texture uploaded with X bytes of 0, and a 4×4 X8 render target cleared with an alpha of 0, both read back through staging textures:

    | | Formats | Emulated mask | Texture bytes (B G R X/A) | Render target bytes |
    |---|---|---|---|---|
    | D3D12 | `BGRX8` | 0 | 10 20 30 0 | 153 102 51 0 |
    | Vulkan, switch off | fallback to `PF_A8R8G8B8` | 0 | 10 20 30 0 | 153 102 51 0 |
    | Vulkan, switch on | `PF_X8R8G8B8` stored as `BGRA8` | 1 | 10 20 30 **255** | 153 102 51 **255** |

  - Pipelines, with the client's G-buffer RT0 temporarily changed to `PF_X8R8G8B8` (its alpha holds the specular intensity), read back after a frame on Vulkan (Release, 1296×759):
    - `PF_A8R8G8B8`, control run: alpha from 12 to 255, with 143k pixels below 255;
    - `PF_X8R8G8B8`, switch on: alpha 255 for all 983,664 pixels.
  - Frame comparison of that X8 G-buffer, Vulkan (switch on) vs D3D12 (real `BGRX8`): mean difference 0.52, the same as the `PF_A8R8G8B8` baseline (0.64). It barely tells the two apart, though: X8 vs A8 only differs by 0.05 in this view.
  - Debug Vulkan run with the switch on and the X8 G-buffer: no validation errors.

## Fixes found by comparing with Donut

```
Fix threading and state bugs found by comparing with Donut

A review of NVIDIA's Donut framework and samples, which use NVRHI the
way its authors intended, turned up one bug and several latent ones.

Turning vsync on or off at runtime did nothing on Vulkan until the next
resize, because the present mode is part of the swap chain. It's now
recreated when vsync changes.

Uploads from loading threads while frames are rendered could fail or
crash on D3D12 and Vulkan: the upload command list and the frame's were
both "immediate" command lists, of which NVRHI allows only one open at
a time, and garbage collection on the render thread wasn't serialized
with the loading threads' submissions. GITechDemo doesn't render while
loading, so it never happened in practice.

A buffer or texture updated between two draws that use it was left in
the copy destination state for the second draw. Uploads now request
the state the resource is used in.

DXGI's built-in Alt+Enter handling is disabled. It switched to
exclusive fullscreen mode behind the renderer's back, after which
every Present() failed.

After a resize, the cached binding sets kept the old render targets
alive until they expired. The cache is now cleared.
```

### Background

The owner asked for a final review of the NVRHI usage against NVIDIA's own: the Donut framework and Donut-Samples (`github.com/NVIDIA-RTX/Donut-Samples`, cloned 2026-12-09, Donut `6908263` with NVRHI `ada8a14`, header version 25), and NVRHI's `doc/` (identical in both versions). All of Donut's app, engine and render code, the samples and the docs were read and compared with this backend.

Most of the backend matched Donut or went further: adapter selection, frame pacing, Vulkan semaphores and out-of-date handling, device-loss recovery (Donut has none), shutdown order, exact cache keys (Donut's `BindingCache` only compares hashes), mip generation (cached per mip), volatile constant buffers. The issues below are the exceptions. The threading ones only show up if a client renders while it loads resources, which GITechDemo doesn't (`FrameworkWin::Run()` only starts rendering once the loading threads are done).

### Vulkan: vsync changes (`RendererNVRHIVulkan`)

- **Bug:** `RendererNVRHI::SetDisplayResolution()` stores the vsync setting, but returns early if the size and fullscreen state are unchanged, so `ApplyDisplayMode()` never ran for a vsync change alone. On DXGI that's fine (the sync interval is a `Present()` argument), but on Vulkan the present mode is chosen when the swap chain is created. The "Recreated by `ApplyDisplayMode()` (window size, vsync)" claim in "NVRHI Vulkan backend: bring-up" was wrong.
- **Fix:** `CreateSwapChain()` remembers the vsync setting it chose the present mode for (`m_bSwapChainVSync`). `WaitForBackBuffer()` marks the swap chain out of date if the setting changed, so the existing out-of-date path recreates it (also deferred while minimized). Donut does the same in `DeviceManager::UpdateWindowSize()`.

### Threading (`RendererNVRHI`, `RendererNVRHIDXGI`)

- **Two immediate command lists.** Both the frame's and the upload command list were created with the default `enableImmediateExecution = true`. NVRHI allows only one open immediate command list (programming guide; its validation layer refuses to open a second one). On D3D12 and Vulkan, loading threads upload while the frame's command list is open, so a frame rendered during loading failed: the validation layer refused to open the frame's command list, and the frame was recorded into an unopened list.
  - **Fix:** the upload command list is not immediate when `SupportsConcurrentCommandLists()` (D3D12, Vulkan). Outside the validation layer, only D3D11 uses the flag, where both lists must stay immediate (they're the same immediate context, and uploads wait for the end of the frame anyway). Donut's `threaded_rendering` and `async_compute` samples record on worker threads the same way.
- **Garbage collection.** The render thread called `runGarbageCollection()` without the upload mutex (DXGI `SwapBuffers()` and `ReleaseRenderTargets()`, and `RendererNVRHI::RunGarbageCollection()` from Vulkan's `SwapBuffers()`/`ReleaseSwapChainResources()`), while loading threads submit and collect under it. In the vendored NVRHI, neither is synchronized:
  - D3D12: `executeCommandLists()` adds to the queue's `commandListsInFlight` deque, which `runGarbageCollection()` pops from (`d3d12-device.cpp`).
  - Vulkan: `Queue::submit()` adds to `m_CommandBuffersInFlight`, and `retireCommandBuffers()` moves completed ones to the command buffer pool (`vulkan-queue.cpp`), which `open()` takes command buffers from (under NVRHI's own lock, which retiring doesn't take).
  - D3D11's garbage collection does nothing.
  - **Fix:** every garbage collection takes `m_tUploadMutex`, and so does the frame command list's `open()` (it was already held there on D3D11). Newer NVRHI versions lock Vulkan submissions and garbage collection internally, but not D3D12's.
- Donut avoids both issues by submitting only from the render thread: its loading threads only read files, and `TextureCache` creates and uploads the textures on the render thread.

### Resource states after in-frame writes (`VertexBufferNVRHI`, `IndexBufferNVRHI`, `TextureNVRHI`)

- **Bug:** `setGraphicsState()` (vendored NVRHI) only requires the states of the vertex buffers, index buffer and binding sets that differ from the previous draw's. `writeBuffer()`/`writeTexture()` transition the resource to `CopyDest` without invalidating that. So a buffer or texture updated inside the frame (`ExecuteCommands()` on the render thread records into the frame's command list) between two draws that use it was still in `CopyDest` for the second draw. GITechDemo's per-frame updates (the UI's vertex and index buffers) always come after a draw with other buffers, so it didn't happen. Newer NVRHI versions fix this (`m_BindingStatesDirty`).
- **Fix:** after the write, `Update()` requests the state the resource is drawn with: `setBufferState(VertexBuffer/IndexBuffer)`, and `UploadMip()` `setTextureState(ShaderResource)` for the written subresource. `setGraphicsState()` always commits pending barriers. On the upload command list it's harmless (the state is restored at `close()` anyway, `keepInitialState`).

### DXGI Alt+Enter (`RendererNVRHIDXGI::CreateSwapChain()`)

- DXGI handles Alt+Enter itself unless told not to, by switching the swap chain to exclusive fullscreen mode. The renderer didn't know (`m_bFullscreen` stayed false, nothing resized the buffers), and every `Present()` then failed: "The application has not called ResizeBuffers or re-created the SwapChain after a fullscreen or windowed transition" (`DXGI_ERROR_INVALID_CALL`).
- **Fix:** `MakeWindowAssociation(hWnd, DXGI_MWA_NO_ALT_ENTER)` after creating the swap chain (also after a device recreation), as in Donut's D3D11 and D3D12 device managers. D3D9 has no such toggle either; display modes only change through `SetDisplayResolution()`. Only that flag: `DXGI_MWA_NO_WINDOW_CHANGES` would also stop DXGI from leaving exclusive fullscreen mode on focus loss, which the alt-tab handling relies on.

### Binding sets of resized render targets (`RendererNVRHI::RebindDynamicRenderTargets()`)

- Binding sets reference their textures. After a resize, the cached binding sets kept the old render targets (sized relative to the back buffer) alive until their entries expired (120 frames unused, purged every 16), or indefinitely while rendering is paused. The cache is now cleared there, as Donut's samples clear their binding caches when the back buffer is resized.

### Other documentation fixes

- "Current state": Vulkan frame pacing waits on the queue's timeline semaphore (it hasn't used event queries since "NVRHI Vulkan backend: device-lost recovery"); Vulkan shaders described in the present tense; `NVRHI_VULKAN` added to the shader target defines (also in `ShaderProgramNVRHI.h`); the threading notes; the NVRHI version note in "Known limitations / TODO".
- Correction notes in "Multi-threaded resource loading (client change)" (the "only one immediate command list" claim) and "NVRHI Vulkan backend: bring-up" (vsync).

### Testing

Temporary client test code (removed): the vsync setting switched off after 300 frames and back on after 900; a thread started after 60 frames that updates a vertex buffer in a loop for 10 s while frames render; and a full-screen triangle update between two of `DepthDownsamplePass`'s draws with it. Debug builds, vsync on.

| | Before the fix | After the fix |
|---|---|---|
| Vulkan | "Two or more immediate command lists cannot be open at the same time" when the thread starts, then the frame recorded into an unopened command list, then an access violation in NVRHI (`GPUTimestampQueriesVulkan::BeginFrame()`) | 6387 uploads during frames, no validation messages, swap chain recreated FIFO → IMMEDIATE → FIFO with the vsync changes, clean exit (the usual 5 VLD leaks) |
| D3D12 | 3150 GPU-based validation errors: `IASetVertexBuffers` ... `D3D12_RESOURCE_STATE_COPY_DEST` ... invalid for use as a vertex buffer (`INVALID_SUBRESOURCE_STATE`), plus the immediate command list errors | 448 uploads during frames, no debug layer or NVRHI messages (0 breaks); the known VLD access violation at exit |
| D3D11 | not run | 366 uploads (between frames, as designed), no messages, no leaks |

- Alt+Enter, sent to the window 20–25 s after start (temporary script outside the repo): D3D12 with DXGI's default handling (the `MakeWindowAssociation()` flags temporarily 0) gives the `Present()` error above on every frame; with the fix, D3D12 and D3D11 run on without any message.
- Resize (`-ResizeSeconds`), D3D12 and Vulkan Debug, with a temporary print: each resize cleared 125–133 cached binding sets, no validation messages.
- Debug, Profile and Release x64 build without warnings.

## Donut-style cache keys

```
Key the binding set, pipeline and sampler caches with typed keys

The caches encoded their keys as vectors of 64 bit values, hashed with
FNV-1a. They now use key structs with == and a hash, as Donut does.
That reuses NVRHI's own comparison and hashing of binding set descs
and framebuffer infos, and avoids a heap allocation per lookup.

The sampler cache, and the render state part of the pipeline key,
were only compared by their hashes. All keys are now compared in full.
```

### What Donut does

- Its caches are `std::unordered_map`s keyed by structs with `==` and a hash.
  - `CommonRenderPasses::PsoCacheKey`: `FramebufferInfo`, shader and `BlendState::RenderTarget`, compared and hashed with NVRHI's `operator==` and `std::hash`.
  - `ForwardShadingPassPipelineKey`: hand-written `==` and `std::hash` over the few inputs the pipeline is built from. The NVRHI states are built from the key, never compared.
  - `BindingCache`: hashes the `BindingSetDesc` and the layout with `nvrhi::hash_combine()`. It's keyed by the hash only; the `*getDesc() == desc` check is an `assert`, so a collision in Release would return the wrong binding set.
- No NVRHI version (v21 vendored here, v25 in Donut, v29 on `main`) has `==` or `std::hash` for `SamplerDesc`, `RasterState` or `DepthStencilState`. Donut doesn't need them: its samplers are created once (`CommonRenderPasses`) and its pipeline keys only hold the inputs that vary.

### Before

- `KeyBuilder` (`RendererNVRHI.cpp`): every key field pushed into a `std::vector<unsigned long long>` (a heap allocation per lookup, about three per draw), hashed with FNV-1a.
- Binding sets and pipelines stored the key vector and compared it on a hit, so they were exact.
- The sampler cache was keyed by the hash only.
- The pipeline key contained `RenderStateNVRHI::GetRenderStateHash()`, a hash of the render state, not the state itself.
- The note in "Key design points" ("64-bit FNV hashes plus full key vectors") was therefore not entirely true.

### After

All in `RendererNVRHI.h`, next to the caches. The maps compare the keys of colliding hashes, so every lookup is exact. `CacheEntry` keeps the handle and the frame it was last used in; the purge of unused binding sets is unchanged.
- **`BindingSetKey`**: the `nvrhi::BindingSetDesc` and the binding layout. `==` is NVRHI's `BindingSetDesc::operator==` (which compares every binding: resource, slot, type, dimension, format and subresources); the hash is `nvrhi::hash_combine()` of the desc and the layout, as in Donut's `BindingCache`. `GetBindingSet()` builds the desc in the key directly.
- **`PipelineKey`**: VS, PS, input layout, VS and PS binding layouts, `nvrhi::FramebufferInfo` (NVRHI's `==` and hash; it also includes the sample quality, which the old key didn't), `RenderStateKey`, and the mask of emulated alpha targets (see "Optional X8 emulation on Vulkan").
- **`RenderStateKey`** (`RenderStateNVRHI.h`, moved out of `RenderStateNVRHI.cpp`): the compact render state that `RenderStateNVRHI::Flush()` builds the NVRHI states from, like `ForwardShadingPassPipelineKey`. Stored instead of its hash (`GetRenderStateKey()`), compared with `memcmp`, hashed as bytes through a `std::hash` specialization (so `nvrhi::hash_combine()` works on it). A `static_assert` checks that it has no padding.
- **`SamplerKey`**: the `nvrhi::SamplerDesc`, with a hand-written `==` and hash over all of its fields. Keying on the desc rather than on the D3D9 sampler state keeps `GetSampler(const nvrhi::SamplerDesc&)` as it was, and D3D9 states that convert to the same desc (e.g. `SF_MIN_MAG_POINT_MIP_NONE` and `..._MIP_POINT`) share a sampler.
- Raw pointers in the keys are safe for the same reason as before: the cached objects reference them, so their addresses can't be reused while the entry exists.

### Testing

- Debug, Profile and Release x64 build without warnings.
- Temporary counters (removed), printed every 300 frames: binding sets, pipelines and samplers created, and cache sizes. Debug, vsync on, with the frame comparison settings (camera and light animation, fog motion and film grain off). The old and the new code give the same numbers, and nothing more is created after warm-up:

  | | Created (binding sets / pipelines / samplers) | Cached binding sets |
  |---|---|---|
  | Vulkan, before and after | 201 / 204 / 12 | 133 |
  | D3D12, before and after | 257 / 204 / 12 | 132 |

- No debug layer, validation layer or NVRHI messages on D3D12, D3D11 and Vulkan (Debug); the usual VLD output at exit.
- Release, same settings, window resized to 1296×759 before the screenshot: D3D11 vs D3D12 mean max-channel difference 0.61 (0.024% of the pixels differ by more than 8), Vulkan vs D3D12 1.36 (0.086%).

## Compile time switch for GPU-based validation

```
Add a compile time switch for D3D12 GPU-based validation

GPU-based validation makes D3D12 Debug builds much slower, especially
the first frame. It can now be turned off with a define in
RendererNVRHID3D12.cpp, NVRHI_D3D12_GPU_BASED_VALIDATION, which is on
in Debug builds by default.
```

- Donut makes GPU-based validation an opt-in (`DeviceCreationParameters::enableGPUValidation`, off by default). Here, at the owner's request, it's a define at the top of `RendererNVRHID3D12.cpp`, next to `LOAD_WINPIX_GPU_CAPTURER_DLL`: `#define NVRHI_D3D12_GPU_BASED_VALIDATION (_DEBUG)`, so the behaviour doesn't change unless it's set to `(0)`. It's a backend setting, not a client one: no other backend has a debug layer that the application enables (D3D9's was enabled in the DirectX control panel), and only D3D12 has GPU-based validation (Vulkan's, in the validation layer, isn't enabled).
- `RendererNVRHID3D12::CreateDevice()` only calls `ID3D12Debug3::SetEnableGPUBasedValidation(true)` if it's set, and logs that it did.

### Testing

- Debug, Profile and Release x64 build without warnings.
- D3D12 Debug, default: "Info: GPU-based validation enabled", and the debug layer's "GPU-Based Validation is enabled" startup message; the client applied its display mode after the first frame at 27.9 s.
- D3D12 Debug, switch temporarily set to `(0)`: neither message, the display mode applied at 3.0 s, no debug layer messages.

## NVRHI idioms from Donut

```
Use NVRHI's idioms for resource states, markers and debug names

The renderer's internal resources (the dummy textures and the zero
vertex buffer) are only written once, so their states are now
permanent, as in Donut: NVRHI no longer tracks them. The client's
resources keep the automatic state tracking, now set up with NVRHI's
enableAutomaticStateTracking() helper, since they can be updated at
any time.

Also: a scoped marker for mip generation, descriptive debug names for
the internal resources and the vertex and index buffers, no setters
that only restate NVRHI's defaults, and no unused last-use frame in
the pipeline cache.
```

### Changes

- **Permanent states** (`RendererNVRHI::CreateInternalResources()`), as in Donut's `CommonRenderPasses` (textures) and `vertex_buffer` sample (buffers). The command list is told which state the resource starts in (`beginTrackingTextureState()`/`beginTrackingBufferState()`), the resource is written, and its state made permanent (`setPermanentTextureState(ShaderResource)`/`setPermanentBufferState(VertexBuffer)`, then `commitBarriers()`). Permanent resources aren't tracked by NVRHI (cheaper on the CPU), but they can't be transitioned anymore, which is fine since they're never written again.
  - The textures are created without an initial state and tracked from `Common` (like Donut's): on Vulkan, a new image's layout is undefined. A first version created them in `CopyDest` and tracked them from there, and the Vulkan validation layer reported `VUID-vkCmdCopyBufferToImage-dstImageLayout-00180` (the layout was still `UNDEFINED`, since NVRHI didn't transition it). Buffers have no layout, so the zero vertex buffer is created and tracked in `CopyDest`, as in the sample.
  - The client's textures, vertex and index buffers keep NVRHI's automatic state tracking: D3D9 allows `Lock()`/`Update()` at any time, and writing to a resource whose state is permanent is an error.
- **`enableAutomaticStateTracking(state)`** (NVRHI's helper, from its tutorial) replaces `setInitialState(state)` + `setKeepInitialState(true)` in `TextureNVRHI::Bind()`, `VertexBufferNVRHI::Bind()` and `IndexBufferNVRHI::Bind()`.
- **Defaults:** `TextureNVRHI::Bind()` and the dummy textures no longer set sample count/quality, UAV, virtual and shared resource flags, depth or mip count to their default values.
- **`nvrhi::utils::ScopedMarker`** replaces the `beginMarker()`/`endMarker()` pair in `GenerateMips()`.
- **Debug names:** `DummyTexture1D`/`2D`/`3D`/`Cube` (were all `DummyTexture`), `VertexBuffer (N vertices)` and `IndexBuffer (N indices)` (were `VertexBufferNVRHI`/`IndexBufferNVRHI`). NVRHI command lists can't be named in this version.
- **Pipeline cache:** the entries no longer have a last-use frame, which nothing read: pipelines are kept for the lifetime of the device, like in Donut (they only depend on shaders, formats and states, and they're expensive to create). Binding sets are still purged when unused.

### Not done: releasing the upload command list after loading

NVRHI's programming guide says that its upload managers never shrink, and that releasing the command list is the only way to free their memory; Donut releases its texture loading command list once loading is done (`TextureCache::LoadingFinished()`). Measured first, with temporary code (removed) that replaced the upload command list at frame 300 after loading, in Release builds: process private bytes before and 120 frames later were 2010.5 → 2016.5 MB on D3D12 (control run without the replacement: 2011.3 → 2011.3 MB) and 2005.1 → 2005.1 MB on Vulkan (control: 1987.1 → 1989.1 MB). Nothing measurable is freed: the upload chunks are reused once their uploads have completed, so the pool stays small. Dropped.

### Testing

- Debug, Profile and Release x64 build without warnings.
- Debug runs on D3D12, D3D11 and Vulkan, with a resize: no debug layer, validation layer or NVRHI messages (after the fix above); the usual VLD output at exit.
- Release runs on all three backends render normally.
