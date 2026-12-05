# SPIRV-Reflect

Vendored for the NVRHI Vulkan backend's shader reflection: descriptor bindings, uniform block layouts and vertex input locations of the SPIR-V that DXC produces. It's compiled into Synesthesia3D as source.

- **Version:** tag `vulkan-sdk-1.4.363.0`
- **Source:** https://github.com/KhronosGroup/SPIRV-Reflect/tree/vulkan-sdk-1.4.363.0
- **Contents** (unmodified): `spirv_reflect.c`, `spirv_reflect.h`, and `include/spirv/unified1/spirv.h`, which `spirv_reflect.h` includes by relative path unless `SPIRV_REFLECT_USE_SYSTEM_SPIRV_H` is defined.

## License

Apache 2.0, see `LICENSE`.
