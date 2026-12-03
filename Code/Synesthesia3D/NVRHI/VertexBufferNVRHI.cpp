/**
 * @file        VertexBufferNVRHI.cpp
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

#include "VertexBufferNVRHI.h"
using namespace Synesthesia3D;

#if ENABLE_NVRHI

#include "RendererNVRHI.h"

#include "VertexFormatNVRHI.h"
#include "IndexBufferNVRHI.h"

VertexBufferNVRHI::VertexBufferNVRHI(VertexFormatNVRHI* const vertexFormat, const unsigned int vertexCount, IndexBufferNVRHI* const indexBuffer, const BufferUsage usage)
    : VertexBuffer(vertexFormat, vertexCount, indexBuffer, usage)
{
    if (vertexCount != 0)
        Bind();
}

VertexBufferNVRHI::~VertexBufferNVRHI()
{
    Unbind();
}

void VertexBufferNVRHI::Enable(const unsigned int offset)
{
    // Vertex buffers are bound at draw time (see RendererNVRHI::DrawVertexBuffer())
}

void VertexBufferNVRHI::Disable()
{
}

void VertexBufferNVRHI::Lock(const BufferLocking lockMode)
{
    // The data is stored in system memory (see Buffer) and uploaded on Update()
}

void VertexBufferNVRHI::Unlock()
{
}

void VertexBufferNVRHI::Update()
{
    if (!m_pVertexBuffer || !GetData())
        return;

    RendererNVRHI::GetInstance()->ExecuteCommands(
        [this](nvrhi::ICommandList* commandList)
        {
            commandList->writeBuffer(m_pVertexBuffer, GetData(), GetSize());
        }
    );
}

void VertexBufferNVRHI::Bind()
{
    if (m_pVertexBuffer || GetSize() == 0)
        return;

    nvrhi::BufferDesc vertexBufferDesc;
    vertexBufferDesc
        .setByteSize(GetSize())
        .setIsVertexBuffer(true)
        .setDebugName("VertexBufferNVRHI")
        .setInitialState(nvrhi::ResourceStates::VertexBuffer)
        .setKeepInitialState(true);
    m_pVertexBuffer = RendererNVRHI::GetInstance()->GetDevice()->createBuffer(vertexBufferDesc);
    assert(m_pVertexBuffer);

    Update();
}

void VertexBufferNVRHI::Unbind()
{
    m_pVertexBuffer = nullptr;
}

#endif // ENABLE_NVRHI
