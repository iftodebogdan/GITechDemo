#include "stdafx.h"

#include "VertexFormatNVRHI.h"
using namespace Synesthesia3D;

#if ENABLE_NVRHI

#include <d3dcommon.h>

#include "RendererNVRHI.h"
#include "ShaderProgramNVRHI.h"
#include "MappingsNVRHI.h"

VertexFormatNVRHI::VertexFormatNVRHI(const unsigned int attributeCount)
    : VertexFormat(attributeCount)
{

}

VertexFormatNVRHI::~VertexFormatNVRHI()
{
    Unbind();
}

void VertexFormatNVRHI::Enable()
{
    // Input layouts are bound at draw time (see RendererNVRHI::DrawVertexBuffer())
}

void VertexFormatNVRHI::Disable()
{

}

void VertexFormatNVRHI::Update()
{
    // Input layouts are created on demand, since they depend on the vertex shader
    m_tInputLayoutCache.clear();
}

void VertexFormatNVRHI::Bind()
{
    Update();
}

void VertexFormatNVRHI::Unbind()
{
    m_tInputLayoutCache.clear();
}

nvrhi::IInputLayout* const VertexFormatNVRHI::GetInputLayout(ShaderProgramNVRHI* const vertexShader)
{
    return GetInputLayoutEntry(vertexShader).pInputLayout;
}

const bool VertexFormatNVRHI::UsesDummyVertexBuffer(ShaderProgramNVRHI* const vertexShader)
{
    return GetInputLayoutEntry(vertexShader).bUsesDummyVertexBuffer;
}

VertexFormatNVRHI::InputLayoutEntry& VertexFormatNVRHI::GetInputLayoutEntry(ShaderProgramNVRHI* const vertexShader)
{
    nvrhi::IShader* const shader = vertexShader->GetShaderNVRHI();

    auto it = m_tInputLayoutCache.find(shader);
    if (it != m_tInputLayoutCache.end())
        return it->second;

    if (RendererNVRHI::GetInstance()->GetShaderBytecodeFormat() == ShaderBytecodeFormat::SPIRV)
        return m_tInputLayoutCache[shader] = CreateInputLayoutByLocation(vertexShader);

    std::vector<nvrhi::VertexAttributeDesc> attributes;
    std::vector<std::string> providedSemantics;
    std::vector<unsigned int> providedSemanticCounts;

    // NVRHI derives the semantic index of each element from its position in an attribute array (see
    // VertexAttributeDesc::arraySize), so attributes sharing the same semantic must be grouped in runs of
    // the same format, with contiguous offsets and semantic indices starting at 0.
    std::vector<bool> processed(GetAttributeCount(), false);
    for (unsigned int i = 0; i < GetAttributeCount(); i++)
    {
        if (processed[i])
            continue;

        const VertexAttributeSemantic semantic = GetAttributeSemantic(i);

        // Gather all attributes with this semantic, indexed by semantic index
        std::vector<int> attrBySemanticIdx;
        for (unsigned int j = i; j < GetAttributeCount(); j++)
        {
            if (GetAttributeSemantic(j) != semantic)
                continue;

            processed[j] = true;

            const unsigned int semIdx = GetSemanticIndex(j);
            if (attrBySemanticIdx.size() <= semIdx)
                attrBySemanticIdx.resize(semIdx + 1, -1);
            assert(attrBySemanticIdx[semIdx] == -1); // Duplicate semantic
            attrBySemanticIdx[semIdx] = (int)j;
        }

        // Semantic indices must start at 0 (NVRHI limitation, see above)
        const int first = attrBySemanticIdx[0];
        assert(first != -1);
        if (first == -1)
            continue;

        // Find the longest valid run starting at semantic index 0
        unsigned int runLength = 1;
        for (unsigned int s = 1; s < attrBySemanticIdx.size(); s++)
        {
            const int attr = attrBySemanticIdx[s];
            if (attr == -1 ||
                GetAttributeType(attr) != GetAttributeType(first) ||
                GetOffset(attr) != GetOffset(first) + s * GetAttributeTypeSize(GetAttributeType(first)))
                break;

            runLength++;
        }

        // Attributes that don't fit in the run cannot be expressed through NVRHI's input layout interface
        assert(runLength == attrBySemanticIdx.size());

        // Not supported (D3D9 expands these to float, for which there is no DXGI equivalent)
        assert(GetAttributeType(first) != VAT_SHORT2 && GetAttributeType(first) != VAT_SHORT4);

        nvrhi::VertexAttributeDesc attrDesc;
        attrDesc.setName(VertexAttributeSemanticNVRHI[semantic])
            .setFormat(VertexAttributeTypeNVRHI[GetAttributeType(first)])
            .setArraySize(runLength)
            .setBufferIndex(0)
            .setOffset(GetOffset(first))
            .setElementStride(GetStride());
        attributes.push_back(attrDesc);

        providedSemantics.push_back(VertexAttributeSemanticNVRHI[semantic]);
        providedSemanticCounts.push_back(runLength);
    }

    // Add dummy elements for the shader inputs which are not provided by the vertex format
    bool usesDummyVertexBuffer = false;
    std::vector<std::string> missingSemantics;
    std::vector<unsigned int> missingSemanticCounts;
    std::vector<unsigned int> missingSemanticTypes;

    for (const ShaderProgramNVRHI::InputSignatureElement& elem : vertexShader->GetInputSignature())
    {
        bool provided = false;
        for (unsigned int i = 0; i < providedSemantics.size(); i++)
        {
            if (_stricmp(providedSemantics[i].c_str(), elem.szSemanticName.c_str()) == 0)
            {
                // A shader input with a higher semantic index than what the vertex format provides
                // can't be expressed through NVRHI's input layout interface (see above)
                assert(elem.nSemanticIndex < providedSemanticCounts[i]);
                provided = true;
                break;
            }
        }

        if (provided)
            continue;

        bool found = false;
        for (unsigned int i = 0; i < missingSemantics.size(); i++)
        {
            if (_stricmp(missingSemantics[i].c_str(), elem.szSemanticName.c_str()) == 0)
            {
                missingSemanticCounts[i] = Math::Max(missingSemanticCounts[i], elem.nSemanticIndex + 1);
                found = true;
                break;
            }
        }

        if (!found)
        {
            missingSemantics.push_back(elem.szSemanticName);
            missingSemanticCounts.push_back(elem.nSemanticIndex + 1);
            missingSemanticTypes.push_back(elem.nComponentType);
        }
    }

    for (unsigned int i = 0; i < missingSemantics.size(); i++)
    {
        nvrhi::Format format = nvrhi::Format::RGBA32_FLOAT;
        if (missingSemanticTypes[i] == D3D_REGISTER_COMPONENT_UINT32)
            format = nvrhi::Format::RGBA32_UINT;
        else if (missingSemanticTypes[i] == D3D_REGISTER_COMPONENT_SINT32)
            format = nvrhi::Format::RGBA32_SINT;

        assert(missingSemanticCounts[i] * 16u <= DummyVertexBufferSize);

        nvrhi::VertexAttributeDesc attrDesc;
        attrDesc.setName(missingSemantics[i])
            .setFormat(format)
            .setArraySize(missingSemanticCounts[i])
            .setBufferIndex(DummyVertexBufferSlot)
            .setOffset(0)
            .setElementStride(0);
        attributes.push_back(attrDesc);

        usesDummyVertexBuffer = true;
    }

    InputLayoutEntry entry;
    entry.pShader = shader;
    entry.pInputLayout = RendererNVRHI::GetInstance()->GetDevice()->createInputLayout(attributes.data(), (uint32_t)attributes.size(), shader);
    entry.bUsesDummyVertexBuffer = usesDummyVertexBuffer;
    assert(entry.pInputLayout);

    return m_tInputLayoutCache[shader] = entry;
}

VertexFormatNVRHI::InputLayoutEntry VertexFormatNVRHI::CreateInputLayoutByLocation(ShaderProgramNVRHI* const vertexShader)
{
    // Vulkan matches vertex attributes with the shader's inputs by location (not by semantic), and NVRHI assigns the
    // locations in the order of the attributes (see its createInputLayout()). So the input layout has exactly one
    // attribute per shader input, in location order (the SPIR-V input signature is sorted by location, see
    // ShaderProgramNVRHI), with the vertex format's attribute of the same semantic, or a dummy attribute.
    std::vector<nvrhi::VertexAttributeDesc> attributes;
    bool usesDummyVertexBuffer = false;

    const auto addDummyAttribute = [&](const std::string& name, const unsigned int componentType)
    {
        nvrhi::Format format = nvrhi::Format::RGBA32_FLOAT;
        if (componentType == D3D_REGISTER_COMPONENT_UINT32)
            format = nvrhi::Format::RGBA32_UINT;
        else if (componentType == D3D_REGISTER_COMPONENT_SINT32)
            format = nvrhi::Format::RGBA32_SINT;

        nvrhi::VertexAttributeDesc attrDesc;
        attrDesc.setName(name)
            .setFormat(format)
            .setArraySize(1)
            .setBufferIndex(DummyVertexBufferSlot)
            .setOffset(0)
            .setElementStride(0);
        attributes.push_back(attrDesc);
        usesDummyVertexBuffer = true;
    };

    for (const ShaderProgramNVRHI::InputSignatureElement& elem : vertexShader->GetInputSignature())
    {
        assert(elem.nLocation != ~0u);

        // NVRHI can't express gaps between locations, so they're filled with (unused) dummy attributes
        while (attributes.size() < elem.nLocation)
            addDummyAttribute("UNUSED", D3D_REGISTER_COMPONENT_FLOAT32);

        int attr = -1;
        for (unsigned int i = 0; i < GetAttributeCount() && attr < 0; i++)
        {
            if (GetSemanticIndex(i) == elem.nSemanticIndex &&
                _stricmp(VertexAttributeSemanticNVRHI[GetAttributeSemantic(i)].c_str(), elem.szSemanticName.c_str()) == 0)
                attr = (int)i;
        }

        if (attr < 0)
        {
            // Not provided by the vertex format (see UsesDummyVertexBuffer())
            addDummyAttribute(elem.szSemanticName, elem.nComponentType);
            continue;
        }

        // Not supported (D3D9 expands these to float, for which there is no DXGI/Vulkan equivalent)
        assert(GetAttributeType(attr) != VAT_SHORT2 && GetAttributeType(attr) != VAT_SHORT4);

        nvrhi::VertexAttributeDesc attrDesc;
        attrDesc.setName(elem.szSemanticName)
            .setFormat(VertexAttributeTypeNVRHI[GetAttributeType(attr)])
            .setArraySize(1)
            .setBufferIndex(0)
            .setOffset(GetOffset(attr))
            .setElementStride(GetStride());
        attributes.push_back(attrDesc);
    }

    nvrhi::IShader* const shader = vertexShader->GetShaderNVRHI();

    InputLayoutEntry entry;
    entry.pShader = shader;
    entry.pInputLayout = RendererNVRHI::GetInstance()->GetDevice()->createInputLayout(attributes.data(), (uint32_t)attributes.size(), shader);
    entry.bUsesDummyVertexBuffer = usesDummyVertexBuffer;
    assert(entry.pInputLayout);

    return entry;
}

#endif // ENABLE_NVRHI
