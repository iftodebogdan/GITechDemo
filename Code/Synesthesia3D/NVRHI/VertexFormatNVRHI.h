/**
 * @file        VertexFormatNVRHI.h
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
        // (bound in slot DummyVertexBufferSlot), since D3D12 requires all shader inputs to be provided.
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

        std::unordered_map<nvrhi::IShader*, InputLayoutEntry> m_tInputLayoutCache;

        friend class ResourceManagerNVRHI;
    };
}

#endif // ENABLE_NVRHI

#endif // VERTEXFORMATNVRHI_H
