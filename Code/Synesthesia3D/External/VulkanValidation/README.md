# Vulkan validation layer (`VK_LAYER_KHRONOS_validation`)

Vendored so that Debug builds of the NVRHI Vulkan backend can enable the Khronos validation layer without an installed Vulkan SDK. The Synesthesia3D post-build step copies it to `<output folder>/VulkanLayers/` in Debug x64 builds. The renderer points the Vulkan loader at that folder through `VK_ADD_LAYER_PATH` before creating the instance. If the folder is missing, it runs without validation and logs a warning.

- **Version:** Khronos "Nightly build 2026-12-05", built from commit `16a0af0451783ff0443a4477339585e63eb97fa5` on `main` (manifest `api_version` 1.4.370).
  Khronos only publishes Windows binaries as this nightly build; tagged `vulkan-sdk-*` releases only carry Android binaries. To update, download the same asset again and record its date and commit here.
- **Source:** https://github.com/KhronosGroup/Vulkan-ValidationLayers/releases/tag/nightly (`Validation_Layers_Windows_64.zip`)
- **Contents** (unmodified): `bin/x64/VkLayer_khronos_validation.dll` and its manifest `VkLayer_khronos_validation.json`. The manifest references the DLL by relative path, so the two must stay together.
- The Vulkan loader (`vulkan-1.dll`) isn't vendored: it's installed with the GPU driver.

## License

Apache 2.0, see `LICENSE.txt` (from the same commit).
