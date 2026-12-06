#ifndef SHADERCOMPILERNVRHI_H
#define SHADERCOMPILERNVRHI_H

#include "ResourceData.h"

#if ENABLE_NVRHI

#include <functional>
#include <string>
#include <vector>

#include <nvrhi/nvrhi.h>

struct ID3D11ShaderReflection;
struct ID3D12ShaderReflection;
struct SpvReflectShaderModule;

namespace Synesthesia3D
{
    // The shader bytecode format expected by a graphics API
    enum class ShaderBytecodeFormat
    {
        DXBC,   // Shader Model 5.0, compiled with FXC (D3D11)
        DXIL,   // Shader Model 6.0, compiled with DXC (D3D12)
        SPIRV,  // Shader Model 6.0 HLSL compiled to SPIR-V with DXC (Vulkan)
    };

    struct ShaderCompileDesc
    {
        ShaderBytecodeFormat        eFormat = ShaderBytecodeFormat::DXBC;
        nvrhi::ShaderType           eStage = nvrhi::ShaderType::None;   // Vertex or Pixel
        std::string                 szEntryPoint;

        // Source code: either a file (#include paths are relative to it), or a string
        std::string                 szFilePath;
        const char*                 pSource = nullptr;
        std::string                 szSourceName;                       // Name of the source string, used in error messages

        std::vector<std::string>    arrDefines;                         // Defines without a value
    };

    struct ShaderCompileResult
    {
        std::vector<unsigned char>  arrBytecode;
        // DXIL: the reflection data part (DXC_OUT_REFLECTION). DXBC and SPIR-V: empty (reflected from the bytecode).
        std::vector<unsigned char>  arrReflection;
        std::string                 szMessages;                         // Errors and warnings
    };

    /**
     * @brief   Compiles shaders for the NVRHI backends.
     *
     * @details DXBC is compiled with FXC (d3dcompiler_47.dll, part of Windows). DXIL is compiled with DXC, from
     *          the vendored dxcompiler.dll (Code/Synesthesia3D/External/DXC), which is loaded from the directory of
     *          the Synesthesia3D DLL on first use. DXC signs DXIL through dxil.dll, which must be in the same directory.
     *
     *          SPIR-V is compiled for Vulkan 1.2 with the D3D constant buffer layout (-fvk-use-dx-layout), so that
     *          constant buffer offsets are the same as in DXBC/DXIL. Vertex shader resources go to descriptor set 0,
     *          pixel shader resources to set 1 (the per-stage binding layouts, see ShaderProgramNVRHI). DXC assigns the
     *          binding numbers (sequentially within a set), and they're read back with SPIRV-Reflect.
     *
     *          Thread safe: shaders are compiled concurrently on the worker threads which load resources.
     */
    namespace ShaderCompilerNVRHI
    {
        // Returns false (and the compiler's messages) if compilation failed
        const bool Compile(const ShaderCompileDesc& desc, ShaderCompileResult& result);

        // Create the shader reflection interface of a compiled DXBC/DXIL shader and pass it to the given function,
        // which must not keep it. Return false if the interface couldn't be created, or the function's result.
        const bool ReflectDXBC(const ShaderCompileResult& result, const std::function<const bool(ID3D11ShaderReflection* const)>& reflect);
        const bool ReflectDXIL(const ShaderCompileResult& result, const std::function<const bool(ID3D12ShaderReflection* const)>& reflect);
        // Same for SPIR-V, with a SPIRV-Reflect shader module
        const bool ReflectSPIRV(const ShaderCompileResult& result, const std::function<const bool(const SpvReflectShaderModule&)>& reflect);
    }
}

#endif // ENABLE_NVRHI

#endif // SHADERCOMPILERNVRHI_H
