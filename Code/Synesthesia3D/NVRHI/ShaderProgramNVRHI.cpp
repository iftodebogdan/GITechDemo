/**
 * @file        ShaderProgramNVRHI.cpp
 *
 * @note        This file is part of the "Synesthesia3D" graphics engine
 *
 * @copyright   Copyright (C) Iftode Bogdan-Marius <iftode.bogdan@gmail.com>
 *
 * @copyright
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 * @copyright
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 * @copyright
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <http://www.gnu.org/licenses/>.
 */

#include "stdafx.h"

#include "ShaderProgramNVRHI.h"
using namespace Synesthesia3D;

#if ENABLE_NVRHI

#include <fstream>
#include <iterator>

#include <d3dcompiler.h>
#pragma comment(lib, "d3dcompiler.lib")
#pragma comment(lib, "dxguid.lib")

#include "RendererNVRHI.h"
#include "TextureNVRHI.h"

namespace
{
    template<typename T>
    struct ComPtr
    {
        T* p = nullptr;
        ~ComPtr() { if (p) p->Release(); }
        T** operator&() { return &p; }
        T* operator->() const { return p; }
        operator T*() const { return p; }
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
    unsigned int GetTypeSizeSM5(ID3D11ShaderReflectionType* const type)
    {
        D3D11_SHADER_TYPE_DESC td;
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
                ID3D11ShaderReflectionType* const memberType = type->GetMemberTypeByIndex(m);
                D3D11_SHADER_TYPE_DESC mtd;
                memberType->GetDesc(&mtd);
                structSize = Math::Max(structSize, mtd.Offset + GetTypeSizeSM5(memberType));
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
    void BuildRepackTable(ID3D11ShaderReflectionType* const type, const unsigned int dstBase,
        unsigned int& sm3Register, std::vector<ShaderProgramNVRHI::RepackEntry>& repack)
    {
        D3D11_SHADER_TYPE_DESC td;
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
            const unsigned int stride = (GetTypeSizeSM5(type) / elements + 15) & ~15u;
            assert(elements == 1 || stride > 0);

            for (unsigned int e = 0; e < elements; e++)
            {
                for (unsigned int m = 0; m < td.Members; m++)
                {
                    ID3D11ShaderReflectionType* const memberType = type->GetMemberTypeByIndex(m);
                    D3D11_SHADER_TYPE_DESC mtd;
                    memberType->GetDesc(&mtd);
                    BuildRepackTable(memberType, dstBase + e * stride + mtd.Offset, sm3Register, repack);
                }
            }
            break;
        }

        default:
            assert(false); // Unsupported variable class (e.g. objects)
            break;
        }
    }

    InputType GetInputType(const D3D11_SHADER_TYPE_DESC& td)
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

    const bool IsIdentifierChar(const char c)
    {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
    }

    // Searches the (preprocessed) source code for a declaration such as "sampler1D Name"
    const bool IsDeclaredAs(const std::string& source, const char* const type, const std::string& name)
    {
        const size_t typeLen = strlen(type);
        for (size_t pos = source.find(type); pos != std::string::npos; pos = source.find(type, pos + typeLen))
        {
            if (pos > 0 && IsIdentifierChar(source[pos - 1]))
                continue;

            size_t namePos = pos + typeLen;
            if (namePos >= source.size() || IsIdentifierChar(source[namePos]))
                continue;

            while (namePos < source.size() && isspace((unsigned char)source[namePos]))
                namePos++;

            if (source.compare(namePos, name.size(), name) == 0 &&
                (namePos + name.size() >= source.size() || !IsIdentifierChar(source[namePos + name.size()])))
                return true;
        }

        return false;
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

    std::string szEntryPoint = entryPoint ? entryPoint : "";
    const char* profile = nullptr;
    nvrhi::ShaderType shaderType = nvrhi::ShaderType::None;

    std::vector<D3D_SHADER_MACRO> macros;

    switch (GetProgramType())
    {
    case SPT_VERTEX:
        profile = "vs_5_0";
        shaderType = nvrhi::ShaderType::Vertex;
        if (szEntryPoint.empty())
            szEntryPoint = "vsmain";
        macros.push_back({ "VERTEX", "" });
        break;
    case SPT_PIXEL:
        profile = "ps_5_0";
        shaderType = nvrhi::ShaderType::Pixel;
        if (szEntryPoint.empty())
            szEntryPoint = "psmain";
        macros.push_back({ "PIXEL", "" });
        break;
    default:
        assert(false);
        return false;
    }

#if defined(_DEBUG) || defined(_PROFILE)
    macros.push_back({ "DEBUG", "" });
#endif
    macros.push_back({ "HLSL", "" });
    macros.push_back({ "NVRHI", "" });
    // NB: do NOT define 'D3D9', it enables the half-pixel offset correction.
    macros.push_back({ nullptr, nullptr });

    // Shaders are written in SM3 syntax (e.g. sampler2D, tex2D) so enable backwards compatibility.
    UINT flags = D3DCOMPILE_ENABLE_BACKWARDS_COMPATIBILITY;
#if defined(_DEBUG)
    flags |= D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION;
#elif defined(_PROFILE)
    flags |= D3DCOMPILE_DEBUG | D3DCOMPILE_OPTIMIZATION_LEVEL3;
#else
    flags |= D3DCOMPILE_OPTIMIZATION_LEVEL3;
#endif

    const std::wstring wFilePath(filePath, filePath + strlen(filePath));

    ComPtr<ID3DBlob> pCode;
    ComPtr<ID3DBlob> pErrors;
    const HRESULT hr = D3DCompileFromFile(
        wFilePath.c_str(), macros.data(), D3D_COMPILE_STANDARD_FILE_INCLUDE,
        szEntryPoint.c_str(), profile, flags, 0, &pCode, &pErrors);

    m_szErrors.clear();
    if (pErrors)
    {
        m_szErrors.assign((const char*)pErrors->GetBufferPointer(), pErrors->GetBufferSize());
        S3D_DBGPRINT("%s\n", m_szErrors.c_str());
    }

    if (FAILED(hr) || !pCode)
    {
        S3D_DBGPRINT("Failed to compile shader \"%s\" (entry point: \"%s\")\n", filePath, szEntryPoint.c_str());
        assert(false);
        return false;
    }

    // Keep the bytecode, so that the GPU objects can be recreated without recompiling (see CreateDeviceObjects())
    m_eShaderType = shaderType;
    m_szDebugName = std::string(filePath) + " (" + szEntryPoint + ")";
    m_szCompiledEntryPoint = szEntryPoint;
    m_arrBytecode.assign((const unsigned char*)pCode->GetBufferPointer(), (const unsigned char*)pCode->GetBufferPointer() + pCode->GetBufferSize());

    // The preprocessed source code is used to recover information lost in the
    // conversion from SM3 to SM5 syntax (see Reflect())
    std::string preprocessedSource;
    {
        std::ifstream file(filePath, std::ios::binary);
        const std::string source((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());

        ComPtr<ID3DBlob> pText;
        ComPtr<ID3DBlob> pPreprocessErrors;
        if (SUCCEEDED(D3DPreprocess(source.data(), source.size(), filePath, macros.data(), D3D_COMPILE_STANDARD_FILE_INCLUDE, &pText, &pPreprocessErrors)) && pText)
            preprocessedSource.assign((const char*)pText->GetBufferPointer(), pText->GetBufferSize());
        else
            assert(false);
    }

    if (!Reflect(pCode->GetBufferPointer(), pCode->GetBufferSize(), preprocessedSource))
    {
        assert(false);
        return false;
    }

    CreateDeviceObjects();

    // The base class builds the input description table from the reflection data
    m_arrInputDesc.clear();
    return ShaderProgram::Compile(filePath, entryPoint);
}

const bool ShaderProgramNVRHI::Reflect(const void* const bytecode, const size_t bytecodeSize, const std::string& preprocessedSource)
{
    ComPtr<ID3D11ShaderReflection> pReflection;
    HRESULT hr = D3DReflect(bytecode, bytecodeSize, IID_ID3D11ShaderReflection, (void**)&pReflection);
    if (FAILED(hr))
        return false;

    D3D11_SHADER_DESC shaderDesc;
    hr = pReflection->GetDesc(&shaderDesc);
    if (FAILED(hr))
        return false;

    // Resource bindings
    std::vector<D3D11_SHADER_INPUT_BIND_DESC> arrTextures;

    for (UINT i = 0; i < shaderDesc.BoundResources; i++)
    {
        D3D11_SHADER_INPUT_BIND_DESC bindDesc;
        pReflection->GetResourceBindingDesc(i, &bindDesc);

        switch (bindDesc.Type)
        {
        case D3D_SIT_CBUFFER:
        {
            ID3D11ShaderReflectionConstantBuffer* const pCB = pReflection->GetConstantBufferByName(bindDesc.Name);
            D3D11_SHADER_BUFFER_DESC cbDesc;
            pCB->GetDesc(&cbDesc);

            ConstantBuffer cb;
            cb.szName = cbDesc.Name;
            cb.nSlot = bindDesc.BindPoint;
            // Rounded up to 256 bytes: D3D11.1 binds constant buffer ranges in units of 16 constants (see NVRHI's
            // XSSetConstantBuffers1() calls), and D3D12 constant buffer views are 256 byte aligned as well
            cb.nSizeBytes = (cbDesc.Size + 255u) & ~255u;
            cb.arrData.resize(cb.nSizeBytes, 0);
            cb.bDirty = true;
            cb.nLastWrittenFrame = ~0ull;

            const unsigned int cbIdx = (unsigned int)m_arrConstantBuffers.size();
            m_arrConstantBuffers.push_back(cb);

            // Each variable in the cbuffer is exposed as a separate constant
            // (in practice, there's a single struct variable in each cbuffer)
            for (UINT v = 0; v < cbDesc.Variables; v++)
            {
                ID3D11ShaderReflectionVariable* const pVar = pCB->GetVariableByIndex(v);
                D3D11_SHADER_VARIABLE_DESC varDesc;
                pVar->GetDesc(&varDesc);
                ID3D11ShaderReflectionType* const pType = pVar->GetType();
                D3D11_SHADER_TYPE_DESC typeDesc;
                pType->GetDesc(&typeDesc);

                Constant constant;
                constant.szName = varDesc.Name;
                constant.eInputType = GetInputType(typeDesc);
                constant.nRows = typeDesc.Rows;
                constant.nColumns = typeDesc.Columns;
                constant.nArrayElements = typeDesc.Elements > 0 ? typeDesc.Elements : 1;
                constant.nStructMembers = typeDesc.Members;
                constant.nConstantBuffer = cbIdx;

                unsigned int sm3RegisterCount = 0;
                BuildRepackTable(pType, varDesc.StartOffset, sm3RegisterCount, constant.arrRepack);
                constant.nRegisterCount = sm3RegisterCount;

                m_arrConstants.push_back(constant);
            }
            break;
        }

        case D3D_SIT_TEXTURE:
            arrTextures.push_back(bindDesc);
            break;

        case D3D_SIT_SAMPLER:
        {
            Sampler smp;
            smp.szName = bindDesc.Name;
            smp.nSamplerSlot = bindDesc.BindPoint;
            smp.nTextureSlot = ~0u;
            smp.eInputType = IT_SAMPLER;
            smp.eDimension = nvrhi::TextureDimension::Texture2D;
            m_arrSamplers.push_back(smp);
            break;
        }

        default:
            assert(false); // Unsupported resource type
            break;
        }
    }

    // Match each sampler with its corresponding texture (with /Gec, FXC splits
    // each SM3 sampler into a sampler and a texture with the same name)
    for (Sampler& smp : m_arrSamplers)
    {
        for (const D3D11_SHADER_INPUT_BIND_DESC& tex : arrTextures)
        {
            if (smp.szName == tex.Name)
            {
                smp.nTextureSlot = tex.BindPoint;
                ConvertDimension(tex.Dimension, smp.eInputType, smp.eDimension);

                // FXC's backwards compatibility mode converts sampler1D to Texture2D, so recover the declared
                // type from the source code (1D textures are also created as 2D textures, see TextureTypeNVRHI)
                if (smp.eInputType == IT_SAMPLER2D && IsDeclaredAs(preprocessedSource, "sampler1D", smp.szName))
                    smp.eInputType = IT_SAMPLER1D;

                break;
            }
        }

        assert(smp.nTextureSlot != ~0u);
        assert(smp.nSamplerSlot < MAX_NUM_PSAMPLERS);
    }

    // A texture without a matching sampler would mean that the shader uses the
    // separate texture/sampler syntax, which is not supported by the base interface
    assert(arrTextures.size() == m_arrSamplers.size());

    // Input signature (used to build input layouts)
    if (GetProgramType() == SPT_VERTEX)
    {
        for (UINT i = 0; i < shaderDesc.InputParameters; i++)
        {
            D3D11_SIGNATURE_PARAMETER_DESC paramDesc;
            pReflection->GetInputParameterDesc(i, &paramDesc);

            // Skip system values (e.g. SV_VertexID)
            if (paramDesc.SystemValueType != D3D_NAME_UNDEFINED)
                continue;

            InputSignatureElement elem;
            elem.szSemanticName = paramDesc.SemanticName;
            elem.nSemanticIndex = paramDesc.SemanticIndex;
            elem.nComponentCount =
                ((paramDesc.Mask & 1) ? 1 : 0) +
                ((paramDesc.Mask & 2) ? 1 : 0) +
                ((paramDesc.Mask & 4) ? 1 : 0) +
                ((paramDesc.Mask & 8) ? 1 : 0);
            elem.nComponentType = paramDesc.ComponentType;
            m_arrInputSignature.push_back(elem);
        }
    }

    return true;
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
    assert(m_pShader);

    // Volatile constant buffers (their CPU side copies are kept, and uploaded again on the next draw)
    for (ConstantBuffer& cb : m_arrConstantBuffers)
    {
        nvrhi::BufferDesc bufferDesc;
        bufferDesc.byteSize = cb.nSizeBytes;
        bufferDesc.isConstantBuffer = true;
        bufferDesc.isVolatile = true;
        bufferDesc.maxVersions = 64; // Only relevant for Vulkan
        bufferDesc.debugName = cb.szName;
        cb.pBuffer = device->createBuffer(bufferDesc);
        assert(cb.pBuffer);

        cb.bDirty = true;
        cb.nLastWrittenFrame = ~0ull;
    }

    // Create the binding layout for this program (each stage has its own binding layout,
    // because FXC numbers the registers of each stage independently)
    nvrhi::BindingLayoutDesc layoutDesc;
    layoutDesc.visibility = m_eShaderType;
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
        assert(m_pBindingLayout);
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
        return m_arrSamplers[handle - m_arrConstants.size()].nSamplerSlot;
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
