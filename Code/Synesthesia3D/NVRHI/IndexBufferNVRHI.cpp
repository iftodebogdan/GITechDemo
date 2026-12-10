#include "stdafx.h"

#include "IndexBufferNVRHI.h"
using namespace Synesthesia3D;

#if ENABLE_NVRHI

#include <string>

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
            // Request the state for drawing explicitly, see VertexBufferNVRHI::Update()
            commandList->setBufferState(m_pIndexBuffer, nvrhi::ResourceStates::IndexBuffer);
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
        .setDebugName("IndexBuffer (" + std::to_string(GetElementCount()) + " indices)")
        .enableAutomaticStateTracking(nvrhi::ResourceStates::IndexBuffer);
    m_pIndexBuffer = RendererNVRHI::GetInstance()->GetDevice()->createBuffer(indexBufferDesc);
    // Fails if the device was removed: the buffer stays unbound until the device is recreated (Update() checks for it)
    assert(m_pIndexBuffer || RendererNVRHI::GetInstance()->IsDeviceLost());

    Update();
}

void IndexBufferNVRHI::Unbind()
{
    m_pIndexBuffer = nullptr;
}

#endif // ENABLE_NVRHI
