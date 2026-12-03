/**
 * @file        IndexBufferNVRHI.cpp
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

#include "IndexBufferNVRHI.h"
using namespace Synesthesia3D;

#if ENABLE_NVRHI

#include "RendererNVRHI.h"
#include "MappingsNVRHI.h"

IndexBufferNVRHI::IndexBufferNVRHI(const unsigned int indexCount, const IndexBufferFormat indexFormat, const BufferUsage usage)
    : IndexBuffer(indexCount, indexFormat, usage)
{
    if (indexCount != 0)
        Bind();
}

IndexBufferNVRHI::~IndexBufferNVRHI()
{
    Unbind();
}

void IndexBufferNVRHI::Enable()
{
    // Index buffers are bound at draw time (see RendererNVRHI::DrawVertexBuffer())
}

void IndexBufferNVRHI::Disable()
{
}

void IndexBufferNVRHI::Lock(const BufferLocking lockMode)
{
    // The data is stored in system memory (see Buffer) and uploaded on Update()
}

void IndexBufferNVRHI::Unlock()
{
}

void IndexBufferNVRHI::Update()
{
    if (!m_pIndexBuffer || !GetData())
        return;

    RendererNVRHI::GetInstance()->ExecuteCommands(
        [this](nvrhi::ICommandList* commandList)
        {
            commandList->writeBuffer(m_pIndexBuffer, GetData(), GetSize());
        }
    );
}

const nvrhi::Format IndexBufferNVRHI::GetFormatNVRHI() const
{
    return IndexBufferFormatNVRHI[GetIndexFormat()];
}

void IndexBufferNVRHI::Bind()
{
    if (m_pIndexBuffer || GetSize() == 0)
        return;

    nvrhi::BufferDesc indexBufferDesc;
    indexBufferDesc
        .setByteSize(GetSize())
        .setIsIndexBuffer(true)
        .setInitialState(nvrhi::ResourceStates::IndexBuffer)
        .setKeepInitialState(true)
        .setDebugName("IndexBufferNVRHI");
    m_pIndexBuffer = RendererNVRHI::GetInstance()->GetDevice()->createBuffer(indexBufferDesc);
    assert(m_pIndexBuffer);

    Update();
}

void IndexBufferNVRHI::Unbind()
{
    m_pIndexBuffer = nullptr;
}

#endif // ENABLE_NVRHI
