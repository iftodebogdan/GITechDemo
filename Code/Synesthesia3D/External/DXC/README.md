# DirectX Shader Compiler (DXC)

Vendored so that the NVRHI D3D12 (DXIL) and Vulkan (SPIR-V) backends can compile shaders at runtime without an installed SDK. The Windows SDK's DXC can't be used for Vulkan: it is built without SPIR-V code generation.

- **Version:** v1.9.2609 (`dxcompiler.dll` 1.9.2609.5, commit `01b62ad47`)
- **Source:** https://github.com/microsoft/DirectXShaderCompiler/releases/tag/v1.9.2609 (`dxc_2026_09_29.zip`)
- **Contents** (copied unmodified from the release; x64 only, like NVRHI):
  - `bin/x64/dxcompiler.dll`: the compiler. It is loaded at runtime and copied to the output folder by the Synesthesia3D post-build step.
  - `bin/x64/dxil.dll`: DXIL signing/validation. D3D12 only accepts signed DXIL. Also copied to the output folder.
  - `bin/x64/dxc.exe`: command line compiler, used by tools such as shader compile checks. Not copied to the output folder.
  - `inc/`: the release's headers (`dxcapi.h`, `d3d12shader.h`, ...).
- Not vendored: `dxv.exe`, the import libraries (the DLL is loaded dynamically), and the arm64/x86 binaries.

## Licenses

- `LICENSE-LLVM.txt`: DXC itself (University of Illinois/NCSA Open Source License).
- `LICENCE-MIT.txt`: parts of DXC under MIT.
- `LICENSE-MS.txt`: `dxil.dll`, which is Microsoft-licensed distributable code. Read its distribution requirements before redistributing builds.
