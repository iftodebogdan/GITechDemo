#include "stdafx.h"

#include "ShaderProgramNVRHI.h"
using namespace Synesthesia3D;

#if ENABLE_NVRHI

#include <algorithm>

#include <d3d11shader.h>
#include <d3d12shader.h>
#include <SPIRV-Reflect/spirv_reflect.h>

#include "RendererNVRHI.h"
#include "ShaderCompilerNVRHI.h"
#include "TextureNVRHI.h"

// Development check: also compiles every DXBC/DXIL shader to SPIR-V, and compares the SPIR-V reflection tables
// (constant buffers, repack tables, samplers, input signature) with the D3D ones. The results are printed with
// S3D_DBGPRINT (Debug builds). Enable it when changing the SPIR-V reflection code, and run on D3D11/D3D12.
#define S3D_NVRHI_CHECK_SPIRV_REFLECTION (0)

namespace
{
#if S3D_NVRHI_CHECK_SPIRV_REFLECTION
    void CheckSPIRVReflection(const ShaderCompileDesc& desc, const bool isVertexShader,
        const std::vector<ShaderProgramNVRHI::ConstantBuffer>& constantBuffers, const std::vector<ShaderProgramNVRHI::Constant>& constants,
        const std::vector<ShaderProgramNVRHI::Sampler>& samplers, const std::vector<ShaderProgramNVRHI::InputSignatureElement>& inputSignature);
#endif

    // The D3D11 (DXBC) and D3D12 (DXIL) shader reflection interfaces are identical apart from their names,
    // so the reflection code is shared through these traits
    struct ReflectionD3D11
    {
        typedef ID3D11ShaderReflection                  Reflection;
        typedef ID3D11ShaderReflectionConstantBuffer    ConstantBuffer;
        typedef ID3D11ShaderReflectionVariable          Variable;
        typedef ID3D11ShaderReflectionType              Type;
        typedef D3D11_SHADER_DESC                       ShaderDesc;
        typedef D3D11_SHADER_BUFFER_DESC                BufferDesc;
        typedef D3D11_SHADER_VARIABLE_DESC              VariableDesc;
        typedef D3D11_SHADER_TYPE_DESC                  TypeDesc;
        typedef D3D11_SHADER_INPUT_BIND_DESC            BindDesc;
        typedef D3D11_SIGNATURE_PARAMETER_DESC          ParameterDesc;
    };

    struct ReflectionD3D12
    {
        typedef ID3D12ShaderReflection                  Reflection;
        typedef ID3D12ShaderReflectionConstantBuffer    ConstantBuffer;
        typedef ID3D12ShaderReflectionVariable          Variable;
        typedef ID3D12ShaderReflectionType              Type;
        typedef D3D12_SHADER_DESC                       ShaderDesc;
        typedef D3D12_SHADER_BUFFER_DESC                BufferDesc;
        typedef D3D12_SHADER_VARIABLE_DESC              VariableDesc;
        typedef D3D12_SHADER_TYPE_DESC                  TypeDesc;
        typedef D3D12_SHADER_INPUT_BIND_DESC            BindDesc;
        typedef D3D12_SIGNATURE_PARAMETER_DESC          ParameterDesc;
    };

    ShaderProgramNVRHI::ComponentType GetComponentType(const D3D_SHADER_VARIABLE_TYPE type)
    {
        switch (type)
        {
        case D3D_SVT_FLOAT:
            return ShaderProgramNVRHI::CT_FLOAT;
        case D3D_SVT_INT:
            return ShaderProgramNVRHI::CT_INT;
        case D3D_SVT_UINT:
            return ShaderProgramNVRHI::CT_UINT;
        case D3D_SVT_BOOL:
            return ShaderProgramNVRHI::CT_BOOL;
        default:
            assert(false); // Unsupported constant type (e.g. double)
            return ShaderProgramNVRHI::CT_FLOAT;
        }
    }

    // Size in bytes of a (SM5 packed) variable of the given type
    template<typename R>
    unsigned int GetTypeSizeSM5(typename R::Type* const type)
    {
        typename R::TypeDesc td;
        type->GetDesc(&td);
        const unsigned int elements = td.Elements > 0 ? td.Elements : 1;

        switch (td.Class)
        {
        case D3D_SVC_SCALAR:
        case D3D_SVC_VECTOR:
            return (elements - 1) * 16 + td.Columns * 4;
        case D3D_SVC_MATRIX_COLUMNS:
            return (elements * td.Columns - 1) * 16 + td.Rows * 4;
        case D3D_SVC_MATRIX_ROWS:
            return (elements * td.Rows - 1) * 16 + td.Columns * 4;
        case D3D_SVC_STRUCT:
        {
            unsigned int structSize = 0;
            for (unsigned int m = 0; m < td.Members; m++)
            {
                typename R::Type* const memberType = type->GetMemberTypeByIndex(m);
                typename R::TypeDesc mtd;
                memberType->GetDesc(&mtd);
                structSize = Math::Max(structSize, mtd.Offset + GetTypeSizeSM5<R>(memberType));
            }
            const unsigned int stride = (structSize + 15) & ~15u;
            return (elements - 1) * stride + structSize;
        }
        default:
            assert(false);
            return 0;
        }
    }

    // Walks a reflected type and generates the copy operations from the SM3 register layout
    // (where every scalar, vector, matrix column/row and array element occupies a separate
    // 16 byte register) to the SM5 cbuffer layout.
    template<typename R>
    void BuildRepackTable(typename R::Type* const type, const unsigned int dstBase,
        unsigned int& sm3Register, std::vector<ShaderProgramNVRHI::RepackEntry>& repack)
    {
        typename R::TypeDesc td;
        type->GetDesc(&td);
        const unsigned int elements = td.Elements > 0 ? td.Elements : 1;

        ShaderProgramNVRHI::RepackEntry entry;

        switch (td.Class)
        {
        case D3D_SVC_SCALAR:
        case D3D_SVC_VECTOR:
            for (unsigned int e = 0; e < elements; e++)
            {
                entry.nSrcOffset = sm3Register++ * 16;
                entry.nDstOffset = dstBase + e * 16;
                entry.nComponents = (unsigned char)td.Columns;
                entry.eType = GetComponentType(td.Type);
                repack.push_back(entry);
            }
            break;

        case D3D_SVC_MATRIX_COLUMNS:
            // Each register holds a column
            for (unsigned int e = 0; e < elements; e++)
            {
                for (unsigned int c = 0; c < td.Columns; c++)
                {
                    entry.nSrcOffset = sm3Register++ * 16;
                    entry.nDstOffset = dstBase + (e * td.Columns + c) * 16;
                    entry.nComponents = (unsigned char)td.Rows;
                    entry.eType = GetComponentType(td.Type);
                    repack.push_back(entry);
                }
            }
            break;

        case D3D_SVC_MATRIX_ROWS:
            // Each register holds a row
            for (unsigned int e = 0; e < elements; e++)
            {
                for (unsigned int r = 0; r < td.Rows; r++)
                {
                    entry.nSrcOffset = sm3Register++ * 16;
                    entry.nDstOffset = dstBase + (e * td.Rows + r) * 16;
                    entry.nComponents = (unsigned char)td.Columns;
                    entry.eType = GetComponentType(td.Type);
                    repack.push_back(entry);
                }
            }
            break;

        case D3D_SVC_STRUCT:
        {
            const unsigned int stride = (GetTypeSizeSM5<R>(type) / elements + 15) & ~15u;
            assert(elements == 1 || stride > 0);

            for (unsigned int e = 0; e < elements; e++)
            {
                for (unsigned int m = 0; m < td.Members; m++)
                {
                    typename R::Type* const memberType = type->GetMemberTypeByIndex(m);
                    typename R::TypeDesc mtd;
                    memberType->GetDesc(&mtd);
                    BuildRepackTable<R>(memberType, dstBase + e * stride + mtd.Offset, sm3Register, repack);
                }
            }
            break;
        }

        default:
            assert(false); // Unsupported variable class (e.g. objects)
            break;
        }
    }

    template<typename R>
    InputType GetInputType(const typename R::TypeDesc& td)
    {
        if (td.Class == D3D_SVC_STRUCT)
            return IT_STRUCT;

        switch (td.Type)
        {
        case D3D_SVT_BOOL:
            return IT_BOOL;
        case D3D_SVT_INT:
        case D3D_SVT_UINT:
            return IT_INT;
        case D3D_SVT_FLOAT:
            return IT_FLOAT;
        default:
            assert(false);
            return IT_NONE;
        }
    }

    // Textures and samplers are paired by name, see the ShaderProgramNVRHI class documentation
    const char* const TextureNameSuffix = ".Texture";
    const char* const SamplerNameSuffix = ".Sampler";

    // Returns the name without the given suffix, or an empty string if the name doesn't end with it
    const std::string StripSuffix(const std::string& name, const char* const suffix)
    {
        const size_t suffixLen = strlen(suffix);
        if (name.size() <= suffixLen || name.compare(name.size() - suffixLen, suffixLen, suffix) != 0)
            return std::string();

        return name.substr(0, name.size() - suffixLen);
    }

    void ConvertDimension(const D3D_SRV_DIMENSION dim, InputType& inputType, nvrhi::TextureDimension& texDim)
    {
        switch (dim)
        {
        case D3D_SRV_DIMENSION_TEXTURE1D:
            inputType = IT_SAMPLER1D;
            texDim = nvrhi::TextureDimension::Texture1D;
            break;
        case D3D_SRV_DIMENSION_TEXTURE2D:
            inputType = IT_SAMPLER2D;
            texDim = nvrhi::TextureDimension::Texture2D;
            break;
        case D3D_SRV_DIMENSION_TEXTURE3D:
            inputType = IT_SAMPLER3D;
            texDim = nvrhi::TextureDimension::Texture3D;
            break;
        case D3D_SRV_DIMENSION_TEXTURECUBE:
            inputType = IT_SAMPLERCUBE;
            texDim = nvrhi::TextureDimension::TextureCube;
            break;
        default:
            assert(false);
            inputType = IT_SAMPLER;
            texDim = nvrhi::TextureDimension::Texture2D;
            break;
        }
    }
}

ShaderProgramNVRHI::ShaderProgramNVRHI(const ShaderProgramType programType,
    const char* srcData, const char* entryPoint, const char* profile)
    : ShaderProgram(programType)
{
    if (strlen(srcData))
        Compile(srcData, entryPoint);
}

ShaderProgramNVRHI::~ShaderProgramNVRHI()
{
    Unbind();
}

void ShaderProgramNVRHI::Enable(ShaderInput* const shaderInput)
{
    RendererNVRHI::GetInstance()->SetActiveShaderProgram(GetProgramType(), this);
    ShaderProgram::Enable(shaderInput);
}

void ShaderProgramNVRHI::Disable()
{
    ShaderProgram::Disable();

    if (RendererNVRHI::GetInstance()->GetActiveShaderProgram(GetProgramType()) == this)
        RendererNVRHI::GetInstance()->SetActiveShaderProgram(GetProgramType(), nullptr);
}

const bool ShaderProgramNVRHI::Compile(const char* filePath, const char* entryPoint)
{
    ReleaseShader();

    RendererNVRHI* const renderer = RendererNVRHI::GetInstance();

    ShaderCompileDesc desc;
    desc.eFormat = renderer->GetShaderBytecodeFormat();
    desc.szFilePath = filePath;
    desc.szEntryPoint = entryPoint ? entryPoint : "";

    switch (GetProgramType())
    {
    case SPT_VERTEX:
        desc.eStage = nvrhi::ShaderType::Vertex;
        if (desc.szEntryPoint.empty())
            desc.szEntryPoint = "vsmain";
        desc.arrDefines.push_back("VERTEX");
        break;
    case SPT_PIXEL:
        desc.eStage = nvrhi::ShaderType::Pixel;
        if (desc.szEntryPoint.empty())
            desc.szEntryPoint = "psmain";
        desc.arrDefines.push_back("PIXEL");
        break;
    default:
        assert(false);
        return false;
    }

#if defined(_DEBUG) || defined(_PROFILE)
    desc.arrDefines.push_back("DEBUG");
#endif
    // The defines which identify the target (see the class documentation). NB: 'D3D9' must NOT be defined:
    // shaders use it to select D3D9 specific code, e.g. the half-pixel offset correction.
    desc.arrDefines.push_back("HLSL");
    desc.arrDefines.push_back("NVRHI");
    desc.arrDefines.push_back(renderer->GetShaderTargetDefine());

    ShaderCompileResult result;
    const bool compiled = ShaderCompilerNVRHI::Compile(desc, result);

    m_szErrors = result.szMessages;
    if (!m_szErrors.empty())
        S3D_DBGPRINT("%s\n", m_szErrors.c_str());

    if (!compiled)
    {
        S3D_DBGPRINT("Failed to compile shader \"%s\" (entry point: \"%s\")\n", filePath, desc.szEntryPoint.c_str());
        assert(false);
        return false;
    }

    // Keep the bytecode, so that the GPU objects can be recreated without recompiling (see CreateDeviceObjects())
    m_eShaderType = desc.eStage;
    m_szDebugName = std::string(filePath) + " (" + desc.szEntryPoint + ")";
    m_szCompiledEntryPoint = desc.szEntryPoint;
    m_arrBytecode = result.arrBytecode;

    if (!Reflect(desc.eFormat, result))
    {
        assert(false);
        return false;
    }

#if S3D_NVRHI_CHECK_SPIRV_REFLECTION
    if (desc.eFormat != ShaderBytecodeFormat::SPIRV)
        CheckSPIRVReflection(desc, GetProgramType() == SPT_VERTEX, m_arrConstantBuffers, m_arrConstants, m_arrSamplers, m_arrInputSignature);
#endif

    CreateDeviceObjects();

    // The base class builds the input description table from the reflection data
    m_arrInputDesc.clear();
    return ShaderProgram::Compile(filePath, entryPoint);
}

namespace
{
    // Fills the reflection tables of a shader program from its D3D11 (DXBC) or D3D12 (DXIL) reflection interface
    template<typename R>
    const bool ReflectD3D(typename R::Reflection* const reflection, const bool isVertexShader,
        std::vector<ShaderProgramNVRHI::ConstantBuffer>& constantBuffers, std::vector<ShaderProgramNVRHI::Constant>& constants,
        std::vector<ShaderProgramNVRHI::Sampler>& samplers, std::vector<ShaderProgramNVRHI::InputSignatureElement>& inputSignature)
    {
        typename R::ShaderDesc shaderDesc;
        if (FAILED(reflection->GetDesc(&shaderDesc)))
            return false;

        // Resource bindings
        std::vector<typename R::BindDesc> arrTextures;

        for (UINT i = 0; i < shaderDesc.BoundResources; i++)
        {
            typename R::BindDesc bindDesc;
            reflection->GetResourceBindingDesc(i, &bindDesc);

            switch (bindDesc.Type)
            {
            case D3D_SIT_CBUFFER:
            {
                typename R::ConstantBuffer* const pCB = reflection->GetConstantBufferByName(bindDesc.Name);
                typename R::BufferDesc cbDesc;
                pCB->GetDesc(&cbDesc);

                ShaderProgramNVRHI::ConstantBuffer cb;
                cb.szName = cbDesc.Name;
                cb.nSlot = bindDesc.BindPoint;
                // Rounded up to 256 bytes: D3D11.1 binds constant buffer ranges in units of 16 constants (see NVRHI's
                // XSSetConstantBuffers1() calls), and D3D12 constant buffer views are 256 byte aligned as well
                cb.nSizeBytes = (cbDesc.Size + 255u) & ~255u;
                cb.arrData.resize(cb.nSizeBytes, 0);
                cb.bDirty = true;
                cb.nLastWrittenFrame = ~0ull;

                const unsigned int cbIdx = (unsigned int)constantBuffers.size();
                constantBuffers.push_back(cb);

                // Each variable in the cbuffer is exposed as a separate constant
                // (in practice, there's a single struct variable in each cbuffer)
                for (UINT v = 0; v < cbDesc.Variables; v++)
                {
                    typename R::Variable* const pVar = pCB->GetVariableByIndex(v);
                    typename R::VariableDesc varDesc;
                    pVar->GetDesc(&varDesc);
                    typename R::Type* const pType = pVar->GetType();
                    typename R::TypeDesc typeDesc;
                    pType->GetDesc(&typeDesc);

                    ShaderProgramNVRHI::Constant constant;
                    constant.szName = varDesc.Name;
                    constant.eInputType = GetInputType<R>(typeDesc);
                    constant.nRows = typeDesc.Rows;
                    constant.nColumns = typeDesc.Columns;
                    constant.nArrayElements = typeDesc.Elements > 0 ? typeDesc.Elements : 1;
                    constant.nStructMembers = typeDesc.Members;
                    constant.nConstantBuffer = cbIdx;

                    unsigned int sm3RegisterCount = 0;
                    BuildRepackTable<R>(pType, varDesc.StartOffset, sm3RegisterCount, constant.arrRepack);
                    constant.nRegisterCount = sm3RegisterCount;

                    constants.push_back(constant);
                }
                break;
            }

            case D3D_SIT_TEXTURE:
                arrTextures.push_back(bindDesc);
                break;

            case D3D_SIT_SAMPLER:
            {
                ShaderProgramNVRHI::Sampler smp;
                smp.szName = StripSuffix(bindDesc.Name, SamplerNameSuffix);
                assert(!smp.szName.empty()); // Samplers must be named 'Name.Sampler', see the class documentation
                smp.nSamplerIndex = bindDesc.BindPoint;
                smp.nSamplerSlot = bindDesc.BindPoint;
                smp.nTextureSlot = ~0u;
                smp.eInputType = IT_SAMPLER;
                smp.eDimension = nvrhi::TextureDimension::Texture2D;
                samplers.push_back(smp);
                break;
            }

            default:
                assert(false); // Unsupported resource type
                break;
            }
        }

        // Pair each sampler ('Name.Sampler') with its texture ('Name.Texture')
        for (ShaderProgramNVRHI::Sampler& smp : samplers)
        {
            for (const typename R::BindDesc& tex : arrTextures)
            {
                if (smp.szName == StripSuffix(tex.Name, TextureNameSuffix))
                {
                    smp.nTextureSlot = tex.BindPoint;
                    ConvertDimension(tex.Dimension, smp.eInputType, smp.eDimension);
                    break;
                }
            }

            assert(smp.nTextureSlot != ~0u); // Sampler without a texture
            assert(smp.nSamplerIndex < MAX_NUM_PSAMPLERS);
        }

        // Textures without a sampler can't be bound through the base interface (which binds textures to sampler slots)
        assert(arrTextures.size() == samplers.size());

        // Input signature (used to build input layouts)
        if (isVertexShader)
        {
            for (UINT i = 0; i < shaderDesc.InputParameters; i++)
            {
                typename R::ParameterDesc paramDesc;
                reflection->GetInputParameterDesc(i, &paramDesc);

                // Skip system values (e.g. SV_VertexID)
                if (paramDesc.SystemValueType != D3D_NAME_UNDEFINED)
                    continue;

                ShaderProgramNVRHI::InputSignatureElement elem;
                elem.szSemanticName = paramDesc.SemanticName;
                elem.nSemanticIndex = paramDesc.SemanticIndex;
                elem.nComponentCount =
                    ((paramDesc.Mask & 1) ? 1 : 0) +
                    ((paramDesc.Mask & 2) ? 1 : 0) +
                    ((paramDesc.Mask & 4) ? 1 : 0) +
                    ((paramDesc.Mask & 8) ? 1 : 0);
                elem.nComponentType = paramDesc.ComponentType;
                elem.nLocation = ~0u;
                inputSignature.push_back(elem);
            }
        }

        return true;
    }
}

namespace
{
    ShaderProgramNVRHI::ComponentType GetComponentTypeSPIRV(const SpvReflectTypeDescription& type)
    {
        if (type.type_flags & SPV_REFLECT_TYPE_FLAG_FLOAT)
            return ShaderProgramNVRHI::CT_FLOAT;
        if (type.type_flags & SPV_REFLECT_TYPE_FLAG_INT)
            return type.traits.numeric.scalar.signedness ? ShaderProgramNVRHI::CT_INT : ShaderProgramNVRHI::CT_UINT;
        if (type.type_flags & SPV_REFLECT_TYPE_FLAG_BOOL)
            return ShaderProgramNVRHI::CT_BOOL;

        assert(false); // Unsupported constant type (e.g. double)
        return ShaderProgramNVRHI::CT_FLOAT;
    }

    InputType GetInputTypeSPIRV(const SpvReflectTypeDescription& type)
    {
        if (type.type_flags & SPV_REFLECT_TYPE_FLAG_STRUCT)
            return IT_STRUCT;

        switch (GetComponentTypeSPIRV(type))
        {
        case ShaderProgramNVRHI::CT_BOOL:
            return IT_BOOL;
        case ShaderProgramNVRHI::CT_INT:
        case ShaderProgramNVRHI::CT_UINT:
            return IT_INT;
        default:
            return IT_FLOAT;
        }
    }

    const unsigned int GetArrayElementCount(const SpvReflectArrayTraits& array)
    {
        unsigned int elements = 1;
        for (unsigned int d = 0; d < array.dims_count; d++)
            elements *= array.dims[d];
        return elements;
    }

    // Total number of 32 bit components of a variable (without padding), which is what D3D reflection
    // reports as the column count of a struct
    const unsigned int GetComponentCountSPIRV(const SpvReflectBlockVariable& var)
    {
        const SpvReflectTypeDescription& type = *var.type_description;
        unsigned int components = 0;

        if (type.type_flags & SPV_REFLECT_TYPE_FLAG_STRUCT)
        {
            for (unsigned int m = 0; m < var.member_count; m++)
                components += GetComponentCountSPIRV(var.members[m]);
        }
        else if (type.type_flags & SPV_REFLECT_TYPE_FLAG_MATRIX)
            components = var.numeric.matrix.column_count * var.numeric.matrix.row_count;
        else if (type.type_flags & SPV_REFLECT_TYPE_FLAG_VECTOR)
            components = var.numeric.vector.component_count;
        else
            components = 1;

        return components * GetArrayElementCount(var.array);
    }

    // Same as BuildRepackTable(), for SPIR-V. The shaders are compiled with -fvk-use-dx-layout, so the offsets
    // follow the same packing rules as DXBC/DXIL.
    void BuildRepackTableSPIRV(const SpvReflectBlockVariable& var, const unsigned int dstBase,
        unsigned int& sm3Register, std::vector<ShaderProgramNVRHI::RepackEntry>& repack)
    {
        const SpvReflectTypeDescription& type = *var.type_description;
        const unsigned int elements = GetArrayElementCount(var.array);
        const unsigned int elementStride = var.array.dims_count > 0 ? var.array.stride : 0;

        ShaderProgramNVRHI::RepackEntry entry;

        if (type.type_flags & SPV_REFLECT_TYPE_FLAG_STRUCT)
        {
            for (unsigned int e = 0; e < elements; e++)
                for (unsigned int m = 0; m < var.member_count; m++)
                    BuildRepackTableSPIRV(var.members[m], dstBase + e * elementStride + var.members[m].offset, sm3Register, repack);
        }
        else if (type.type_flags & SPV_REFLECT_TYPE_FLAG_MATRIX)
        {
            // In memory, a matrix is a sequence of vectors, MatrixStride (16) bytes apart: its SPIR-V rows if it's
            // decorated RowMajor, its SPIR-V columns otherwise. DXC swaps rows and columns when translating HLSL
            // matrices (and column_major becomes RowMajor), so these are the same vectors as in the D3D layout,
            // i.e. the HLSL columns of a column_major matrix. Each of them is one SM3 register.
            const bool rowMajor = (var.decoration_flags & SPV_REFLECT_DECORATION_ROW_MAJOR) != 0;
            const unsigned int vectors = rowMajor ? var.numeric.matrix.row_count : var.numeric.matrix.column_count;
            const unsigned int components = rowMajor ? var.numeric.matrix.column_count : var.numeric.matrix.row_count;
            // SPIRV-Reflect reports a MatrixStride of 0 for arrays of matrices. With the D3D packing rules, the
            // vectors of a matrix are always 16 bytes apart.
            const unsigned int vectorStride = var.numeric.matrix.stride ? var.numeric.matrix.stride : 16;

            for (unsigned int e = 0; e < elements; e++)
            {
                for (unsigned int v = 0; v < vectors; v++)
                {
                    entry.nSrcOffset = sm3Register++ * 16;
                    entry.nDstOffset = dstBase + e * elementStride + v * vectorStride;
                    entry.nComponents = (unsigned char)components;
                    entry.eType = GetComponentTypeSPIRV(type);
                    repack.push_back(entry);
                }
            }
        }
        else
        {
            const unsigned int components = (type.type_flags & SPV_REFLECT_TYPE_FLAG_VECTOR) ? var.numeric.vector.component_count : 1;

            for (unsigned int e = 0; e < elements; e++)
            {
                entry.nSrcOffset = sm3Register++ * 16;
                entry.nDstOffset = dstBase + e * elementStride;
                entry.nComponents = (unsigned char)components;
                entry.eType = GetComponentTypeSPIRV(type);
                repack.push_back(entry);
            }
        }
    }

    const nvrhi::TextureDimension ConvertDimensionSPIRV(const SpvDim dim, InputType& inputType)
    {
        switch (dim)
        {
        case SpvDim1D:
            inputType = IT_SAMPLER1D;
            return nvrhi::TextureDimension::Texture1D;
        case SpvDim2D:
            inputType = IT_SAMPLER2D;
            return nvrhi::TextureDimension::Texture2D;
        case SpvDim3D:
            inputType = IT_SAMPLER3D;
            return nvrhi::TextureDimension::Texture3D;
        case SpvDimCube:
            inputType = IT_SAMPLERCUBE;
            return nvrhi::TextureDimension::TextureCube;
        default:
            assert(false);
            inputType = IT_SAMPLER;
            return nvrhi::TextureDimension::Texture2D;
        }
    }

    // Fills the reflection tables of a shader program from its SPIR-V, like ReflectD3D()
    const bool ReflectSPIRV(const SpvReflectShaderModule& module, const bool isVertexShader,
        std::vector<ShaderProgramNVRHI::ConstantBuffer>& constantBuffers, std::vector<ShaderProgramNVRHI::Constant>& constants,
        std::vector<ShaderProgramNVRHI::Sampler>& samplers, std::vector<ShaderProgramNVRHI::InputSignatureElement>& inputSignature)
    {
        // Resource bindings
        uint32_t bindingCount = 0;
        if (spvReflectEnumerateDescriptorBindings(&module, &bindingCount, nullptr) != SPV_REFLECT_RESULT_SUCCESS)
            return false;
        std::vector<SpvReflectDescriptorBinding*> bindings(bindingCount);
        if (spvReflectEnumerateDescriptorBindings(&module, &bindingCount, bindings.data()) != SPV_REFLECT_RESULT_SUCCESS)
            return false;

        // Binding numbers are shared by all resources, so the samplers are indexed in binding order
        std::sort(bindings.begin(), bindings.end(),
            [](const SpvReflectDescriptorBinding* a, const SpvReflectDescriptorBinding* b) { return a->binding < b->binding; });

        std::vector<const SpvReflectDescriptorBinding*> textures;

        for (const SpvReflectDescriptorBinding* const binding : bindings)
        {
            // Descriptor set per stage, see ShaderCompilerNVRHI
            assert(binding->set == (isVertexShader ? 0u : 1u));

            switch (binding->descriptor_type)
            {
            case SPV_REFLECT_DESCRIPTOR_TYPE_UNIFORM_BUFFER:
            {
                const SpvReflectBlockVariable& block = binding->block;

                ShaderProgramNVRHI::ConstantBuffer cb;
                cb.szName = binding->name ? binding->name : "";
                cb.nSlot = binding->binding;
                // Rounded up to 256 bytes, like the D3D constant buffers (see ReflectD3D())
                cb.nSizeBytes = (block.size + 255u) & ~255u;
                cb.arrData.resize(cb.nSizeBytes, 0);
                cb.bDirty = true;
                cb.nLastWrittenFrame = ~0ull;

                const unsigned int cbIdx = (unsigned int)constantBuffers.size();
                constantBuffers.push_back(cb);

                for (unsigned int v = 0; v < block.member_count; v++)
                {
                    const SpvReflectBlockVariable& var = block.members[v];
                    const SpvReflectTypeDescription& type = *var.type_description;

                    ShaderProgramNVRHI::Constant constant;
                    constant.szName = var.name ? var.name : "";
                    constant.eInputType = GetInputTypeSPIRV(type);
                    if (type.type_flags & SPV_REFLECT_TYPE_FLAG_STRUCT)
                    {
                        // Same as D3D reflection: one row, and the total number of components (of one element)
                        constant.nRows = 1;
                        constant.nColumns = GetComponentCountSPIRV(var) / GetArrayElementCount(var.array);
                    }
                    else if (type.type_flags & SPV_REFLECT_TYPE_FLAG_MATRIX)
                    {
                        // HLSL rows are SPIR-V columns (see BuildRepackTableSPIRV())
                        constant.nRows = var.numeric.matrix.column_count;
                        constant.nColumns = var.numeric.matrix.row_count;
                    }
                    else
                    {
                        constant.nRows = 1;
                        constant.nColumns = (type.type_flags & SPV_REFLECT_TYPE_FLAG_VECTOR) ? var.numeric.vector.component_count : 1;
                    }
                    constant.nArrayElements = GetArrayElementCount(var.array);
                    constant.nStructMembers = (type.type_flags & SPV_REFLECT_TYPE_FLAG_STRUCT) ? var.member_count : 0;
                    constant.nConstantBuffer = cbIdx;

                    unsigned int sm3RegisterCount = 0;
                    BuildRepackTableSPIRV(var, var.offset, sm3RegisterCount, constant.arrRepack);
                    constant.nRegisterCount = sm3RegisterCount;

                    constants.push_back(constant);
                }
                break;
            }

            case SPV_REFLECT_DESCRIPTOR_TYPE_SAMPLED_IMAGE:
                textures.push_back(binding);
                break;

            case SPV_REFLECT_DESCRIPTOR_TYPE_SAMPLER:
            {
                ShaderProgramNVRHI::Sampler smp;
                smp.szName = StripSuffix(binding->name ? binding->name : "", SamplerNameSuffix);
                assert(!smp.szName.empty()); // Samplers must be named 'Name.Sampler', see the class documentation
                smp.nSamplerIndex = (unsigned int)samplers.size();
                smp.nSamplerSlot = binding->binding;
                smp.nTextureSlot = ~0u;
                smp.eInputType = IT_SAMPLER;
                smp.eDimension = nvrhi::TextureDimension::Texture2D;
                samplers.push_back(smp);
                break;
            }

            default:
                assert(false); // Unsupported resource type
                break;
            }
        }

        // Pair each sampler ('Name.Sampler') with its texture ('Name.Texture')
        for (ShaderProgramNVRHI::Sampler& smp : samplers)
        {
            for (const SpvReflectDescriptorBinding* const tex : textures)
            {
                if (smp.szName == StripSuffix(tex->name ? tex->name : "", TextureNameSuffix))
                {
                    smp.nTextureSlot = tex->binding;
                    smp.eDimension = ConvertDimensionSPIRV(tex->image.dim, smp.eInputType);
                    break;
                }
            }

            assert(smp.nTextureSlot != ~0u); // Sampler without a texture
            assert(smp.nSamplerIndex < MAX_NUM_PSAMPLERS);
        }

        // Textures without a sampler can't be bound through the base interface (which binds textures to sampler slots)
        assert(textures.size() == samplers.size());

        // Input signature (used to build input layouts), in location order
        if (isVertexShader)
        {
            uint32_t inputCount = 0;
            if (spvReflectEnumerateInputVariables(&module, &inputCount, nullptr) != SPV_REFLECT_RESULT_SUCCESS)
                return false;
            std::vector<SpvReflectInterfaceVariable*> inputs(inputCount);
            if (spvReflectEnumerateInputVariables(&module, &inputCount, inputs.data()) != SPV_REFLECT_RESULT_SUCCESS)
                return false;

            std::sort(inputs.begin(), inputs.end(),
                [](const SpvReflectInterfaceVariable* a, const SpvReflectInterfaceVariable* b) { return a->location < b->location; });

            for (const SpvReflectInterfaceVariable* const input : inputs)
            {
                // Skip system values (e.g. SV_VertexID)
                if (input->decoration_flags & SPV_REFLECT_DECORATION_BUILT_IN)
                    continue;

                // DXC names vertex shader inputs "in.var.<SEMANTIC>", e.g. "in.var.TEXCOORD0"
                const std::string prefix = "in.var.";
                std::string semantic = input->name ? input->name : "";
                assert(semantic.compare(0, prefix.size(), prefix) == 0);
                if (semantic.compare(0, prefix.size(), prefix) == 0)
                    semantic = semantic.substr(prefix.size());

                size_t indexPos = semantic.size();
                while (indexPos > 0 && isdigit((unsigned char)semantic[indexPos - 1]))
                    indexPos--;

                ShaderProgramNVRHI::InputSignatureElement elem;
                elem.szSemanticName = semantic.substr(0, indexPos);
                elem.nSemanticIndex = indexPos < semantic.size() ? (unsigned int)atoi(semantic.c_str() + indexPos) : 0;
                elem.nComponentCount = (input->type_description->type_flags & SPV_REFLECT_TYPE_FLAG_VECTOR) ? input->numeric.vector.component_count : 1;
                switch (GetComponentTypeSPIRV(*input->type_description))
                {
                case ShaderProgramNVRHI::CT_INT:
                    elem.nComponentType = D3D_REGISTER_COMPONENT_SINT32;
                    break;
                case ShaderProgramNVRHI::CT_UINT:
                    elem.nComponentType = D3D_REGISTER_COMPONENT_UINT32;
                    break;
                default:
                    elem.nComponentType = D3D_REGISTER_COMPONENT_FLOAT32;
                    break;
                }
                elem.nLocation = input->location;
                inputSignature.push_back(elem);
            }
        }

        return true;
    }

#if S3D_NVRHI_CHECK_SPIRV_REFLECTION
    // Compiles a shader to SPIR-V as well, and compares its reflection tables with the DXBC/DXIL ones
    void CheckSPIRVReflection(const ShaderCompileDesc& desc, const bool isVertexShader,
        const std::vector<ShaderProgramNVRHI::ConstantBuffer>& constantBuffers, const std::vector<ShaderProgramNVRHI::Constant>& constants,
        const std::vector<ShaderProgramNVRHI::Sampler>& samplers, const std::vector<ShaderProgramNVRHI::InputSignatureElement>& inputSignature)
    {
        ShaderCompileDesc spirvDesc = desc;
        spirvDesc.eFormat = ShaderBytecodeFormat::SPIRV;

        ShaderCompileResult result;
        if (!ShaderCompilerNVRHI::Compile(spirvDesc, result))
        {
            S3D_DBGPRINT("SPIR-V check: %s (%s): compilation failed:\n%s\n", desc.szFilePath.c_str(), desc.szEntryPoint.c_str(), result.szMessages.c_str());
            return;
        }

        std::vector<ShaderProgramNVRHI::ConstantBuffer> spvConstantBuffers;
        std::vector<ShaderProgramNVRHI::Constant> spvConstants;
        std::vector<ShaderProgramNVRHI::Sampler> spvSamplers;
        std::vector<ShaderProgramNVRHI::InputSignatureElement> spvInputSignature;
        if (!ShaderCompilerNVRHI::ReflectSPIRV(result, [&](const SpvReflectShaderModule& module)
            { return ReflectSPIRV(module, isVertexShader, spvConstantBuffers, spvConstants, spvSamplers, spvInputSignature); }))
        {
            S3D_DBGPRINT("SPIR-V check: %s (%s): reflection failed\n", desc.szFilePath.c_str(), desc.szEntryPoint.c_str());
            return;
        }

        unsigned int mismatches = 0;
        auto mismatch = [&](const char* const what, const std::string& name, const long long d3d, const long long spirv)
        {
            S3D_DBGPRINT("SPIR-V check: %s (%s): %s %s: D3D %lld, SPIR-V %lld\n",
                desc.szFilePath.c_str(), desc.szEntryPoint.c_str(), name.c_str(), what, d3d, spirv);
            mismatches++;
        };

        // Expected differences, which are only reported: DXBC/DXIL drop unused constant buffers and textures, while
        // SPIR-V keeps them; and SPIR-V drops unused vertex shader inputs, while DXBC/DXIL keep them in the signature.
        unsigned int unusedConstants = 0, unusedSamplers = 0, unusedInputs = 0;
        for (const ShaderProgramNVRHI::Constant& s : spvConstants)
            if (std::none_of(constants.begin(), constants.end(), [&](const ShaderProgramNVRHI::Constant& c) { return c.szName == s.szName; }))
                unusedConstants++;
        for (const ShaderProgramNVRHI::Sampler& s : spvSamplers)
            if (std::none_of(samplers.begin(), samplers.end(), [&](const ShaderProgramNVRHI::Sampler& c) { return c.szName == s.szName; }))
                unusedSamplers++;

        // Constants (matched by name), including their constant buffer sizes and repack tables
        for (const ShaderProgramNVRHI::Constant& c : constants)
        {
            const auto it = std::find_if(spvConstants.begin(), spvConstants.end(), [&](const ShaderProgramNVRHI::Constant& s) { return s.szName == c.szName; });
            if (it == spvConstants.end())
            {
                mismatch("missing", c.szName, 1, 0);
                continue;
            }

            if (c.eInputType != it->eInputType) mismatch("input type", c.szName, c.eInputType, it->eInputType);
            if (c.nRows != it->nRows) mismatch("rows", c.szName, c.nRows, it->nRows);
            if (c.nColumns != it->nColumns) mismatch("columns", c.szName, c.nColumns, it->nColumns);
            if (c.nArrayElements != it->nArrayElements) mismatch("array elements", c.szName, c.nArrayElements, it->nArrayElements);
            if (c.nStructMembers != it->nStructMembers) mismatch("struct members", c.szName, c.nStructMembers, it->nStructMembers);
            if (c.nRegisterCount != it->nRegisterCount) mismatch("SM3 registers", c.szName, c.nRegisterCount, it->nRegisterCount);
            if (constantBuffers[c.nConstantBuffer].szName != spvConstantBuffers[it->nConstantBuffer].szName)
                mismatch("constant buffer name", c.szName + " (" + constantBuffers[c.nConstantBuffer].szName + " vs " + spvConstantBuffers[it->nConstantBuffer].szName + ")", 0, 0);
            if (constantBuffers[c.nConstantBuffer].nSizeBytes != spvConstantBuffers[it->nConstantBuffer].nSizeBytes)
                mismatch("constant buffer size", c.szName, constantBuffers[c.nConstantBuffer].nSizeBytes, spvConstantBuffers[it->nConstantBuffer].nSizeBytes);

            if (c.arrRepack.size() != it->arrRepack.size())
                mismatch("repack entries", c.szName, c.arrRepack.size(), it->arrRepack.size());
            else
            {
                for (size_t r = 0; r < c.arrRepack.size(); r++)
                {
                    const ShaderProgramNVRHI::RepackEntry& a = c.arrRepack[r];
                    const ShaderProgramNVRHI::RepackEntry& b = it->arrRepack[r];
                    if (a.nSrcOffset != b.nSrcOffset || a.nDstOffset != b.nDstOffset || a.nComponents != b.nComponents || a.eType != b.eType)
                    {
                        S3D_DBGPRINT("SPIR-V check: %s (%s): %s repack entry %u: D3D src %u dst %u comp %u type %u, SPIR-V src %u dst %u comp %u type %u\n",
                            desc.szFilePath.c_str(), desc.szEntryPoint.c_str(), c.szName.c_str(), (unsigned int)r,
                            a.nSrcOffset, a.nDstOffset, a.nComponents, a.eType, b.nSrcOffset, b.nDstOffset, b.nComponents, b.eType);
                        mismatches++;
                        break;
                    }
                }
            }
        }

        // Samplers (matched by name)
        for (const ShaderProgramNVRHI::Sampler& smp : samplers)
        {
            const auto it = std::find_if(spvSamplers.begin(), spvSamplers.end(), [&](const ShaderProgramNVRHI::Sampler& s) { return s.szName == smp.szName; });
            if (it == spvSamplers.end())
            {
                mismatch("missing", smp.szName, 1, 0);
                continue;
            }

            if (smp.eInputType != it->eInputType) mismatch("sampler type", smp.szName, smp.eInputType, it->eInputType);
            if (smp.eDimension != it->eDimension) mismatch("dimension", smp.szName, (long long)smp.eDimension, (long long)it->eDimension);
        }

        // Input signature: each SPIR-V input must be in the D3D signature, in the same order
        size_t previousIndex = 0;
        for (const ShaderProgramNVRHI::InputSignatureElement& b : spvInputSignature)
        {
            const auto it = std::find_if(inputSignature.begin(), inputSignature.end(), [&](const ShaderProgramNVRHI::InputSignatureElement& a)
                { return a.szSemanticName == b.szSemanticName && a.nSemanticIndex == b.nSemanticIndex; });
            const std::string name = b.szSemanticName + std::to_string(b.nSemanticIndex);
            if (it == inputSignature.end())
            {
                mismatch("missing from the D3D input signature", name, 0, 1);
                continue;
            }

            const size_t index = it - inputSignature.begin();
            if (index < previousIndex) mismatch("input order", name, index, previousIndex);
            previousIndex = index;
            if (it->nComponentCount != b.nComponentCount) mismatch("input components", name, it->nComponentCount, b.nComponentCount);
            if (it->nComponentType != b.nComponentType) mismatch("input component type", name, it->nComponentType, b.nComponentType);
        }
        unusedInputs = inputSignature.size() > spvInputSignature.size() ? (unsigned int)(inputSignature.size() - spvInputSignature.size()) : 0u;

        S3D_DBGPRINT("SPIR-V check: %s (%s): %s (%u constants, %u samplers, %u inputs; unused: %u constants and %u samplers only in SPIR-V, %u inputs only in D3D)\n",
            desc.szFilePath.c_str(), desc.szEntryPoint.c_str(), mismatches ? "MISMATCH" : "OK",
            (unsigned int)spvConstants.size(), (unsigned int)spvSamplers.size(), (unsigned int)spvInputSignature.size(),
            unusedConstants, unusedSamplers, unusedInputs);
    }
#endif // S3D_NVRHI_CHECK_SPIRV_REFLECTION
}

const bool ShaderProgramNVRHI::Reflect(const ShaderBytecodeFormat format, const ShaderCompileResult& result)
{
    const bool isVertexShader = GetProgramType() == SPT_VERTEX;

    switch (format)
    {
    case ShaderBytecodeFormat::DXBC:
        return ShaderCompilerNVRHI::ReflectDXBC(result,
            [&](ID3D11ShaderReflection* const reflection)
            {
                return ReflectD3D<ReflectionD3D11>(reflection, isVertexShader,
                    m_arrConstantBuffers, m_arrConstants, m_arrSamplers, m_arrInputSignature);
            });

    case ShaderBytecodeFormat::DXIL:
        return ShaderCompilerNVRHI::ReflectDXIL(result,
            [&](ID3D12ShaderReflection* const reflection)
            {
                return ReflectD3D<ReflectionD3D12>(reflection, isVertexShader,
                    m_arrConstantBuffers, m_arrConstants, m_arrSamplers, m_arrInputSignature);
            });

    case ShaderBytecodeFormat::SPIRV:
        return ShaderCompilerNVRHI::ReflectSPIRV(result,
            [&](const SpvReflectShaderModule& module)
            {
                return ReflectSPIRV(module, isVertexShader,
                    m_arrConstantBuffers, m_arrConstants, m_arrSamplers, m_arrInputSignature);
            });

    default:
        assert(false);
        return false;
    }
}

void ShaderProgramNVRHI::CreateConstantBufferObject(ConstantBuffer& cb)
{
    nvrhi::BufferDesc bufferDesc;
    bufferDesc.byteSize = cb.nSizeBytes;
    bufferDesc.isConstantBuffer = true;
    bufferDesc.isVolatile = true;
    bufferDesc.maxVersions = cb.nMaxVersions; // Only relevant for Vulkan, see ConstantBuffer::nMaxVersions
    bufferDesc.debugName = cb.szName;
    cb.pBuffer = RendererNVRHI::GetInstance()->GetDevice()->createBuffer(bufferDesc);
    // Fails if the device was removed (it's created again when the device is recreated)
    assert(cb.pBuffer || RendererNVRHI::GetInstance()->IsDeviceLost());

    cb.bDirty = true;
    cb.nLastWrittenFrame = ~0ull;
}

void ShaderProgramNVRHI::CreateDeviceObjects()
{
    if (m_arrBytecode.empty())
        return;

    nvrhi::IDevice* const device = RendererNVRHI::GetInstance()->GetDevice();

    nvrhi::ShaderDesc shaderDesc;
    shaderDesc.shaderType = m_eShaderType;
    shaderDesc.debugName = m_szDebugName;
    shaderDesc.entryName = m_szCompiledEntryPoint;

    m_pShader = device->createShader(shaderDesc, m_arrBytecode.data(), m_arrBytecode.size());
    // Fails if the device was removed (it's created again when the device is recreated)
    assert(m_pShader || RendererNVRHI::GetInstance()->IsDeviceLost());

    // Volatile constant buffers (their CPU side copies are kept, and uploaded again on the next draw)
    for (ConstantBuffer& cb : m_arrConstantBuffers)
        CreateConstantBufferObject(cb);

    // Create the binding layout for this program (each stage has its own binding layout,
    // because the compilers number the registers of each stage independently)
    nvrhi::BindingLayoutDesc layoutDesc;
    layoutDesc.visibility = m_eShaderType;
    if (RendererNVRHI::GetInstance()->GetShaderBytecodeFormat() == ShaderBytecodeFormat::SPIRV)
    {
        // Each stage's resources are in their own descriptor set (see ShaderCompilerNVRHI), and the slots are the
        // SPIR-V binding numbers, which are unique within a set (so NVRHI's per-type binding offsets are 0)
        layoutDesc.setRegisterSpaceAndDescriptorSet(m_eShaderType == nvrhi::ShaderType::Vertex ? 0 : 1);
        layoutDesc.bindingOffsets = nvrhi::VulkanBindingOffsets().setShaderResourceOffset(0).setSamplerOffset(0)
            .setConstantBufferOffset(0).setUnorderedAccessViewOffset(0);
    }
    for (const ConstantBuffer& cb : m_arrConstantBuffers)
        layoutDesc.bindings.push_back(nvrhi::BindingLayoutItem::VolatileConstantBuffer(cb.nSlot));
    for (const Sampler& smp : m_arrSamplers)
    {
        layoutDesc.bindings.push_back(nvrhi::BindingLayoutItem::Texture_SRV(smp.nTextureSlot));
        layoutDesc.bindings.push_back(nvrhi::BindingLayoutItem::Sampler(smp.nSamplerSlot));
    }

    if (!layoutDesc.bindings.empty())
    {
        m_pBindingLayout = device->createBindingLayout(layoutDesc);
        assert(m_pBindingLayout || RendererNVRHI::GetInstance()->IsDeviceLost());
    }
}

void ShaderProgramNVRHI::ReleaseDeviceObjects()
{
    m_pShader = nullptr;
    m_pBindingLayout = nullptr;
    for (ConstantBuffer& cb : m_arrConstantBuffers)
        cb.pBuffer = nullptr;
}

void ShaderProgramNVRHI::ReleaseShader()
{
    ReleaseDeviceObjects();
    m_arrBytecode.clear();
    m_arrConstantBuffers.clear();
    m_arrConstants.clear();
    m_arrSamplers.clear();
    m_arrInputSignature.clear();
}

const unsigned int ShaderProgramNVRHI::GetConstantCount() const
{
    return (unsigned int)(m_arrConstants.size() + m_arrSamplers.size());
}

const char* ShaderProgramNVRHI::GetConstantName(const unsigned int handle) const
{
    if (handle < m_arrConstants.size())
        return m_arrConstants[handle].szName.c_str();
    else
        return m_arrSamplers[handle - m_arrConstants.size()].szName.c_str();
}

const InputType ShaderProgramNVRHI::GetConstantType(const unsigned int handle) const
{
    if (handle < m_arrConstants.size())
        return m_arrConstants[handle].eInputType;
    else
        return m_arrSamplers[handle - m_arrConstants.size()].eInputType;
}

const RegisterType ShaderProgramNVRHI::GetConstantRegisterType(const unsigned int handle) const
{
    // All constants are sent through SetFloat() as an image of the SM3 float register file
    if (handle < m_arrConstants.size())
        return RT_FLOAT4;
    else
        return RT_SAMPLER;
}

const unsigned int ShaderProgramNVRHI::GetConstantRegisterIndex(const unsigned int handle) const
{
    if (handle < m_arrConstants.size())
        return handle; // Opaque handle, interpreted by SetFloat()
    else
        return m_arrSamplers[handle - m_arrConstants.size()].nSamplerIndex;
}

const unsigned int ShaderProgramNVRHI::GetConstantRegisterCount(const unsigned int handle) const
{
    if (handle < m_arrConstants.size())
        return m_arrConstants[handle].nRegisterCount;
    else
        return 1u;
}

const unsigned int ShaderProgramNVRHI::GetConstantRowCount(const unsigned int handle) const
{
    if (handle < m_arrConstants.size())
        return m_arrConstants[handle].nRows;
    else
        return 1u;
}

const unsigned int ShaderProgramNVRHI::GetConstantColumnCount(const unsigned int handle) const
{
    if (handle < m_arrConstants.size())
        return m_arrConstants[handle].nColumns;
    else
        return 1u;
}

const unsigned int ShaderProgramNVRHI::GetConstantArrayElementCount(const unsigned int handle) const
{
    if (handle < m_arrConstants.size())
        return m_arrConstants[handle].nArrayElements;
    else
        return 1u;
}

const unsigned int ShaderProgramNVRHI::GetConstantStructMemberCount(const unsigned int handle) const
{
    if (handle < m_arrConstants.size())
        return m_arrConstants[handle].nStructMembers;
    else
        return 0u;
}

const unsigned int ShaderProgramNVRHI::GetConstantSizeBytes(const unsigned int handle) const
{
    if (handle < m_arrConstants.size())
        return m_arrConstants[handle].nRegisterCount * 16u; // Size of the SM3 register image
    else
        return (unsigned int)sizeof(s3dSampler); // Texture index
}

void ShaderProgramNVRHI::SetFloat(const unsigned int registerIndex, const float* const data, const unsigned int registerCount)
{
    assert(registerIndex < m_arrConstants.size());
    if (registerIndex >= m_arrConstants.size())
        return;

    const Constant& constant = m_arrConstants[registerIndex];
    ConstantBuffer& cb = m_arrConstantBuffers[constant.nConstantBuffer];
    const unsigned char* const src = (const unsigned char*)data;
    const unsigned int srcSize = registerCount * 16u;

    for (const RepackEntry& entry : constant.arrRepack)
    {
        if (entry.nSrcOffset + entry.nComponents * 4u > srcSize)
            break;

        assert(entry.nDstOffset + entry.nComponents * 4u <= cb.nSizeBytes);

        const float* const srcComp = (const float*)(src + entry.nSrcOffset);
        unsigned char* const dst = cb.arrData.data() + entry.nDstOffset;

        switch (entry.eType)
        {
        case CT_FLOAT:
            memcpy(dst, srcComp, entry.nComponents * 4u);
            break;
        case CT_INT:
            // The CPU side stores integers as floats (as SM3 does)
            for (unsigned int c = 0; c < entry.nComponents; c++)
                ((int*)dst)[c] = (int)srcComp[c];
            break;
        case CT_UINT:
            for (unsigned int c = 0; c < entry.nComponents; c++)
                ((unsigned int*)dst)[c] = (unsigned int)(int)srcComp[c];
            break;
        case CT_BOOL:
            for (unsigned int c = 0; c < entry.nComponents; c++)
                ((unsigned int*)dst)[c] = srcComp[c] != 0.f ? 1u : 0u;
            break;
        }
    }

    cb.bDirty = true;
}

void ShaderProgramNVRHI::SetInt(const unsigned int registerIndex, const int* const data, const unsigned int registerCount)
{
    // All constants are reported as RT_FLOAT4, so this should never be called
    assert(false);
}

void ShaderProgramNVRHI::SetBool(const unsigned int registerIndex, const bool* const data, const unsigned int registerCount)
{
    // All constants are reported as RT_FLOAT4, so this should never be called
    assert(false);
}

void ShaderProgramNVRHI::SetTexture(const unsigned int registerIndex, const Texture* const tex)
{
    if (tex)
        tex->Enable(registerIndex);
}

void ShaderProgramNVRHI::Bind()
{
    if (m_szSrcFile.length())
        Compile(m_szSrcFile.c_str(), m_szEntryPoint.c_str());
}

void ShaderProgramNVRHI::Unbind()
{
    ReleaseShader();
}

#endif // ENABLE_NVRHI
