#include "stdafx.h"

#include "VertexBufferNVRHI.h"
using namespace Synesthesia3D;

#if ENABLE_NVRHI

#include <string>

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
            // The write leaves the buffer in the CopyDest state, and setGraphicsState() only transitions the vertex
            // buffers of a draw if they differ from the previous draw's, so request the state for drawing explicitly
            // (in case the buffer was updated between two draws which use it, within the frame's command list)
            commandList->setBufferState(m_pVertexBuffer, nvrhi::ResourceStates::VertexBuffer);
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
        .setDebugName("VertexBuffer (" + std::to_string(GetElementCount()) + " vertices)")
        .enableAutomaticStateTracking(nvrhi::ResourceStates::VertexBuffer);
    m_pVertexBuffer = RendererNVRHI::GetInstance()->GetDevice()->createBuffer(vertexBufferDesc);
    // Fails if the device was removed: the buffer stays unbound until the device is recreated (Update() checks for it)
    assert(m_pVertexBuffer || RendererNVRHI::GetInstance()->IsDeviceLost());

    Update();
}

void VertexBufferNVRHI::Unbind()
{
    m_pVertexBuffer = nullptr;
}

#endif // ENABLE_NVRHI
