#ifndef VERTEXFORMATNVRHI_H
#define VERTEXFORMATNVRHI_H

#include "ResourceData.h"

#if ENABLE_NVRHI

#include <unordered_map>

#include <nvrhi/nvrhi.h>

#include "VertexFormat.h"

namespace Synesthesia3D
{
    class ShaderProgramNVRHI;

    class VertexFormatNVRHI : public VertexFormat
    {
    public:
        void Enable() override;
        void Disable() override;
        void Update() override;

        void Bind() override;
        void Unbind() override;

        // Input layouts depend on the vertex shader's input signature: elements which the vertex shader
        // expects, but are not provided by the vertex format, are sourced from a zero filled vertex buffer
        // (bound in slot DummyVertexBufferSlot), since D3D12 and Vulkan require all shader inputs to be provided.
        // On Vulkan, the attributes are matched by location instead of semantic (see CreateInputLayoutByLocation()).
        nvrhi::IInputLayout* const GetInputLayout(ShaderProgramNVRHI* const vertexShader);

        // Whether the input layout created for this vertex shader requires the dummy vertex buffer
        const bool UsesDummyVertexBuffer(ShaderProgramNVRHI* const vertexShader);

        enum { DummyVertexBufferSlot = 1 };
        enum { DummyVertexBufferSize = 256 };

    private:
        VertexFormatNVRHI(const unsigned int attributeCount);
        ~VertexFormatNVRHI();

        struct InputLayoutEntry
        {
            nvrhi::ShaderHandle         pShader;    // Holds a reference to the shader, so that its address remains unique
            nvrhi::InputLayoutHandle    pInputLayout;
            bool                        bUsesDummyVertexBuffer;
        };

        InputLayoutEntry& GetInputLayoutEntry(ShaderProgramNVRHI* const vertexShader);
        // Vulkan: one attribute per shader input, in location order (see the implementation)
        InputLayoutEntry CreateInputLayoutByLocation(ShaderProgramNVRHI* const vertexShader);

        std::unordered_map<nvrhi::IShader*, InputLayoutEntry> m_tInputLayoutCache;

        friend class ResourceManagerNVRHI;
    };
}

#endif // ENABLE_NVRHI

#endif // VERTEXFORMATNVRHI_H
