#include "stdafx.h"

#include "ShaderCompilerNVRHI.h"
using namespace Synesthesia3D;

#if ENABLE_NVRHI

#include <d3dcompiler.h>
#include <d3d12shader.h>
#include <DXC/inc/dxcapi.h>
#include <SPIRV-Reflect/spirv_reflect.h>
#pragma comment(lib, "d3dcompiler.lib")
#pragma comment(lib, "dxguid.lib")

namespace
{
    const std::wstring Widen(const std::string& str)
    {
        // Paths, entry points and defines are ASCII
        return std::wstring(str.begin(), str.end());
    }

    void AppendMessages(std::string& messages, const char* const text, const size_t length)
    {
        if (text && length > 0)
            messages.append(text, strnlen(text, length));
    }

    ////////////////////////////////////////
    // FXC (DXBC)

    const bool CompileFXC(const ShaderCompileDesc& desc, ShaderCompileResult& result)
    {
        std::vector<D3D_SHADER_MACRO> macros;
        for (const std::string& define : desc.arrDefines)
            macros.push_back({ define.c_str(), "" });
        macros.push_back({ nullptr, nullptr });

        const char* const profile = desc.eStage == nvrhi::ShaderType::Vertex ? "vs_5_0" : "ps_5_0";

    #if defined(_DEBUG)
        const UINT flags = D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION;
    #elif defined(_PROFILE)
        const UINT flags = D3DCOMPILE_DEBUG | D3DCOMPILE_OPTIMIZATION_LEVEL3;
    #else
        const UINT flags = D3DCOMPILE_OPTIMIZATION_LEVEL3;
    #endif

        nvrhi::RefCountPtr<ID3DBlob> pCode;
        nvrhi::RefCountPtr<ID3DBlob> pErrors;
        HRESULT hr = E_FAIL;

        if (desc.pSource)
            hr = D3DCompile(desc.pSource, strlen(desc.pSource), desc.szSourceName.c_str(), macros.data(), D3D_COMPILE_STANDARD_FILE_INCLUDE,
                desc.szEntryPoint.c_str(), profile, flags, 0, &pCode, &pErrors);
        else
            hr = D3DCompileFromFile(Widen(desc.szFilePath).c_str(), macros.data(), D3D_COMPILE_STANDARD_FILE_INCLUDE,
                desc.szEntryPoint.c_str(), profile, flags, 0, &pCode, &pErrors);

        if (pErrors)
            AppendMessages(result.szMessages, (const char*)pErrors->GetBufferPointer(), pErrors->GetBufferSize());

        if (FAILED(hr) || !pCode)
            return false;

        const unsigned char* const code = (const unsigned char*)pCode->GetBufferPointer();
        result.arrBytecode.assign(code, code + pCode->GetBufferSize());
        return true;
    }

    ////////////////////////////////////////
    // DXC (DXIL)

    // dxcompiler.dll is loaded on first use, from the directory of the Synesthesia3D DLL (where the post-build step
    // copies it), so that a different dxcompiler.dll on the search path can't be picked up instead
    DxcCreateInstanceProc LoadDXC()
    {
        HMODULE thisModule = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            (LPCWSTR)&LoadDXC, &thisModule);

        wchar_t modulePath[MAX_PATH] = {};
        GetModuleFileNameW(thisModule, modulePath, MAX_PATH);
        std::wstring dir(modulePath);
        dir = dir.substr(0, dir.find_last_of(L"\\/") + 1);

        const std::wstring dxcPath = dir + L"dxcompiler.dll";
        const HMODULE dxc = LoadLibraryExW(dxcPath.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
        if (!dxc)
        {
            S3D_DBGPRINT("Error: Could not load \"%ls\" (error %u)\n", dxcPath.c_str(), GetLastError());
            return nullptr;
        }

        // dxcompiler.dll loads dxil.dll (DXIL signing) when it's first needed. Load it from the same directory now,
        // so that it's the one used.
        const std::wstring dxilPath = dir + L"dxil.dll";
        if (!LoadLibraryExW(dxilPath.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH))
            S3D_DBGPRINT("Warning: Could not load \"%ls\" (error %u), DXIL shaders won't be signed\n", dxilPath.c_str(), GetLastError());

        // The DLLs stay loaded until the process exits
        return (DxcCreateInstanceProc)GetProcAddress(dxc, "DxcCreateInstance");
    }

    DxcCreateInstanceProc GetDxcCreateInstance()
    {
        // Thread safe initialization (shaders are compiled on several threads)
        static const DxcCreateInstanceProc createInstance = LoadDXC();
        return createInstance;
    }

    // Visual Leak Detector (Debug builds) gets confused by DXC's memory management: it reports "new allocation at
    // already allocated address", allocations that DXC keeps for its lifetime as leaks, and crashes on exit.
    // Excluding the DXC modules with VLDDisableModule() doesn't help, so leak detection is paused on the current
    // thread while DXC is used instead (DXC objects must not outlive the scope).
    struct DXCLeakDetectionPause
    {
#if _DEBUG
        DXCLeakDetectionPause() { VLDDisable(); }
        ~DXCLeakDetectionPause() { VLDRestore(); }
#else
        DXCLeakDetectionPause() {}
        ~DXCLeakDetectionPause() {}
#endif
    };

    nvrhi::RefCountPtr<IDxcUtils> CreateDxcUtils()
    {
        nvrhi::RefCountPtr<IDxcUtils> utils;
        if (const DxcCreateInstanceProc createInstance = GetDxcCreateInstance())
            createInstance(CLSID_DxcUtils, IID_PPV_ARGS(&utils));
        return utils;
    }

    const bool CompileDXC(const ShaderCompileDesc& desc, ShaderCompileResult& result)
    {
        const DXCLeakDetectionPause leakDetectionPause; // Must outlive all DXC objects below

        const DxcCreateInstanceProc createInstance = GetDxcCreateInstance();
        if (!createInstance)
        {
            result.szMessages = "dxcompiler.dll could not be loaded";
            return false;
        }

        // DXC objects aren't thread safe, so each compilation creates its own (reusing them per thread made no measurable
        // difference). Compilations run concurrently on the worker threads which load resources. NB: when timing this under
        // a debugger, set _NO_DEBUG_HEAP=1: with the Windows debug heap, concurrent DXC compilations are ~30 times slower.
        nvrhi::RefCountPtr<IDxcUtils> utils;
        nvrhi::RefCountPtr<IDxcCompiler3> compiler;
        nvrhi::RefCountPtr<IDxcIncludeHandler> includeHandler;
        if (FAILED(createInstance(CLSID_DxcUtils, IID_PPV_ARGS(&utils))) ||
            FAILED(createInstance(CLSID_DxcCompiler, IID_PPV_ARGS(&compiler))) ||
            FAILED(utils->CreateDefaultIncludeHandler(&includeHandler)))
        {
            result.szMessages = "Could not create the DXC compiler";
            return false;
        }

        // Source
        nvrhi::RefCountPtr<IDxcBlobEncoding> sourceBlob;
        DxcBuffer source = {};
        std::wstring sourceName;
        if (desc.pSource)
        {
            source.Ptr = desc.pSource;
            source.Size = strlen(desc.pSource);
            source.Encoding = DXC_CP_UTF8;
            sourceName = Widen(desc.szSourceName);
        }
        else
        {
            sourceName = Widen(desc.szFilePath);
            if (FAILED(utils->LoadFile(sourceName.c_str(), nullptr, &sourceBlob)))
            {
                result.szMessages = "Could not read the shader file " + desc.szFilePath;
                return false;
            }
            BOOL known = FALSE;
            UINT32 codePage = DXC_CP_ACP;
            sourceBlob->GetEncoding(&known, &codePage);
            source.Ptr = sourceBlob->GetBufferPointer();
            source.Size = sourceBlob->GetBufferSize();
            source.Encoding = known ? codePage : DXC_CP_ACP;
        }

        // Arguments (the source name is used to resolve #include paths relative to the file)
        std::vector<std::wstring> args;
        args.push_back(sourceName);
        args.push_back(L"-E");
        args.push_back(Widen(desc.szEntryPoint));
        args.push_back(L"-T");
        args.push_back(desc.eStage == nvrhi::ShaderType::Vertex ? L"vs_6_0" : L"ps_6_0");
        for (const std::string& define : desc.arrDefines)
        {
            args.push_back(L"-D");
            args.push_back(Widen(define));
        }
    #if defined(_DEBUG)
        args.push_back(L"-Od");
    #else
        args.push_back(L"-O3");
    #endif

        if (desc.eFormat == ShaderBytecodeFormat::SPIRV)
        {
            args.push_back(L"-spirv");
            args.push_back(L"-fspv-target-env=vulkan1.2");
            // Constant buffers keep the D3D packing rules, so that the offsets are the same as in DXBC/DXIL
            args.push_back(L"-fvk-use-dx-layout");
            // Descriptor set per stage: 0 for vertex shaders, 1 for pixel shaders (see ShaderProgramNVRHI)
            args.push_back(L"-auto-binding-space");
            args.push_back(desc.eStage == nvrhi::ShaderType::Vertex ? L"0" : L"1");
        }

    #if defined(_DEBUG) || defined(_PROFILE)
        // Debug information (shader source in PIX/RenderDoc). For SPIR-V, -Zi emits OpSource/OpLine instructions.
        // NB: the richer -fspv-debug=vulkan-with-source fails to legalize the shaders' texture/sampler structs.
        args.push_back(L"-Zi");
        if (desc.eFormat == ShaderBytecodeFormat::DXIL)
            args.push_back(L"-Qembed_debug");
    #endif

        std::vector<LPCWSTR> argPtrs;
        for (const std::wstring& arg : args)
            argPtrs.push_back(arg.c_str());

        nvrhi::RefCountPtr<IDxcResult> compileResult;
        if (FAILED(compiler->Compile(&source, argPtrs.data(), (UINT32)argPtrs.size(), includeHandler, IID_PPV_ARGS(&compileResult))))
        {
            result.szMessages = "DXC compilation could not be started";
            return false;
        }

        nvrhi::RefCountPtr<IDxcBlobUtf8> errors;
        if (SUCCEEDED(compileResult->GetOutput(DXC_OUT_ERRORS, IID_PPV_ARGS(&errors), nullptr)) && errors)
            AppendMessages(result.szMessages, errors->GetStringPointer(), errors->GetStringLength());

        HRESULT status = E_FAIL;
        compileResult->GetStatus(&status);
        if (FAILED(status))
            return false;

        nvrhi::RefCountPtr<IDxcBlob> object;
        if (FAILED(compileResult->GetOutput(DXC_OUT_OBJECT, IID_PPV_ARGS(&object), nullptr)) || !object)
            return false;

        const unsigned char* const code = (const unsigned char*)object->GetBufferPointer();
        result.arrBytecode.assign(code, code + object->GetBufferSize());

        nvrhi::RefCountPtr<IDxcBlob> reflection;
        if (SUCCEEDED(compileResult->GetOutput(DXC_OUT_REFLECTION, IID_PPV_ARGS(&reflection), nullptr)) && reflection)
        {
            const unsigned char* const data = (const unsigned char*)reflection->GetBufferPointer();
            result.arrReflection.assign(data, data + reflection->GetBufferSize());
        }

        return true;
    }
}

const bool ShaderCompilerNVRHI::Compile(const ShaderCompileDesc& desc, ShaderCompileResult& result)
{
    assert(desc.eStage == nvrhi::ShaderType::Vertex || desc.eStage == nvrhi::ShaderType::Pixel);
    assert(desc.pSource || !desc.szFilePath.empty());

    result = ShaderCompileResult();

    switch (desc.eFormat)
    {
    case ShaderBytecodeFormat::DXBC:
        return CompileFXC(desc, result);
    case ShaderBytecodeFormat::DXIL:
    case ShaderBytecodeFormat::SPIRV:
        return CompileDXC(desc, result);
    default:
        assert(false);
        return false;
    }
}

const bool ShaderCompilerNVRHI::ReflectDXBC(const ShaderCompileResult& result, const std::function<const bool(ID3D11ShaderReflection* const)>& reflect)
{
    nvrhi::RefCountPtr<ID3D11ShaderReflection> reflection;
    if (FAILED(D3DReflect(result.arrBytecode.data(), result.arrBytecode.size(), IID_PPV_ARGS(&reflection))))
        return false;

    return reflect(reflection);
}

const bool ShaderCompilerNVRHI::ReflectDXIL(const ShaderCompileResult& result, const std::function<const bool(ID3D12ShaderReflection* const)>& reflect)
{
    const DXCLeakDetectionPause leakDetectionPause; // Must outlive all DXC objects below

    nvrhi::RefCountPtr<IDxcUtils> utils = CreateDxcUtils();
    if (!utils || result.arrReflection.empty())
        return false;

    const DxcBuffer buffer = { result.arrReflection.data(), result.arrReflection.size(), 0 };
    nvrhi::RefCountPtr<ID3D12ShaderReflection> reflection;
    if (FAILED(utils->CreateReflection(&buffer, IID_PPV_ARGS(&reflection))))
        return false;

    return reflect(reflection);
}

const bool ShaderCompilerNVRHI::ReflectSPIRV(const ShaderCompileResult& result, const std::function<const bool(const SpvReflectShaderModule&)>& reflect)
{
    SpvReflectShaderModule module = {};
    if (spvReflectCreateShaderModule(result.arrBytecode.size(), result.arrBytecode.data(), &module) != SPV_REFLECT_RESULT_SUCCESS)
        return false;

    const bool reflected = reflect(module);
    spvReflectDestroyShaderModule(&module);
    return reflected;
}

#endif // ENABLE_NVRHI
