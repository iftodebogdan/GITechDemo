# Known issues

Defects waiting to be fixed. **Delete an entry when you fix it**, and add the ones you find.

Unless an entry says otherwise, it was found by reading the code on 2026-12-20 and has **not been reproduced**, and its suggested fix is untried. Confirm the problem before changing anything. How the surrounding code works is in [ARCHITECTURE.md](ARCHITECTURE.md).

## Fix first

| Where | Problem | Suggested fix |
|---|---|---|
| `ResourceManager::ReleaseAll()` | clears the resource lists but not the free-slot lists, so a later `Create*` can write past the end of an empty list. Harmless when followed only by shutdown | clear the free-slot lists too |
| `Texture::Bind()`, `Texture::SetDynamicSizeRatios()` | for ratio-sized render target textures, free the shadow copy without nulling `m_pData`. If `GetMipData()` had allocated it, the pointer dangles and is freed again later | set `m_pData` to `nullptr` after `delete[]` |
| `ShaderInput::SetIntArray()` | for `int` registers the copy size is a register count used as a byte count, so elements are truncated | copy `nColumns * sizeof(int)` bytes per element |
| `IndexBuffer::GetIndex()` | reads 32 bits regardless of format; wrong for `IBF_INDEX16` | read according to `GetIndexFormat()` |
| `ShaderProgram::CommitShaderInput(input)` | vertex shader textures and sampler states are bound to the pixel sampler slots, so vertex texture fetch does not work | offset vertex shader slots by `D3DVERTEXTEXTURESAMPLER0`; `SamplerState` also needs to track those slots |
| `ColorUtility::ConvertToDXT1()` | uses the height as row pitch, so `TextureCompiler` output is wrong for non-square images | use the width, as `ConvertFromDXT1()` does |

## Other defects

| Where | Problem | Suggested fix |
|---|---|---|
| `ShaderProgram::CommitShaderInput()` (no argument) | passes `nullptr` to an overload that asserts on it and then dereferences it in a second assert. No caller in the engine, tools or client | make both asserts allow `nullptr`, which means "the current input" |
| `ShaderProgram::Compile()` | appends to the constant table without clearing it; `ShaderProgramD3D9::Bind()` calls it again, which would duplicate every entry. `BindAll()` does not currently bind shaders | clear the table before describing the inputs |
| `Texture::ComputeTextureProperties()` | the mip count ignores depth (`Math::Max(x, y, x)`) | `Math::Max(x, y, z)` |
| `Texture::ComputeTextureProperties()` | compressed mips use `size / 4` rounded down, so sizes that are not multiples of 4 are under-allocated | round up |
| `RenderTarget`, ratio-sized MRT constructor | asserts that no format is `PF_NONE`, so a depth-only target (`targetCount = 0`) trips it | drop the assert, as in the fixed-size one |
| `TextureD3D9::Lock()` (cube overload) | for non-dynamic textures ORs `~D3DLOCK_DISCARD` into the flags instead of masking the flag out | match the 2D overload |
| `TextureD3D9::Update()` | copies `m_nRowPitch` bytes per row from the shadow copy; over-reads if the driver pads rows | copy the source row size |
| x86 `Debug` tools | access violation inside `vld_x86.dll` at startup (seen with `TextureCompiler`; same before the repository split). Cause not investigated | |
| `tools/external` | `assimp.dll` needs the Visual C++ 2013 runtime and `DevIL.dll` / `ILU.dll` the 2005 one; without them the tools exit before `main` | newer builds of the libraries |
| `RendererD3D9On12.cpp` | links `d3d12.lib` normally, so the engine DLL imports `d3d12.dll` and cannot load before Windows 10, even for plain Direct3D 9. The import is confirmed; loading on an older Windows was not tried | delay-load `d3d12.dll`, or build with `ENABLE_D3D9_ON_12` set to 0 |
| `RendererD3D9::SetDisplayResolution()` | ignores an offset-only change | store the offset even when the present parameters are unchanged |
| `RendererD3D9::SetDisplayResolution()` | the return value does not reflect a failed reset | return the result of `ResetDevice()` |

## Smaller things and missing features

| Where | Problem |
|---|---|
| `ColorUtility` | DXT3 and DXT5 conversion is not implemented, so `TextureCompiler` cannot convert to or from them or generate their mips |
| `HalfFloat` | 0.0 converts to the smallest normal half (about 6e-5) |
| `Profiler.cpp` | `new char[]` released with `delete` |
| `Texture::GenerateMips()` | loops over six faces even for non-cube textures |
| `ReleaseRenderTarget()` | leaves the target's textures alive; decide whether that is intended |
| asset loading | `LZ4_decompress_fast` and unchecked sizes make untrusted files unsafe |
| error handling | several failure paths are only `assert`s, which vanish in Release |
| tools | the exit code is 0 on failure |
| tools | the `-d` path is passed unquoted to `system()` |
