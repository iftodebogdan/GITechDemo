#include "stdafx.h"

#include <Synesthesia3D/VertexBuffer.h>
#include <Synesthesia3D/VertexFormat.h>
#include <Synesthesia3D/IndexBuffer.h>
using namespace Synesthesia3D;

VertexBuffer::VertexBuffer(VertexFormat* const vertexFormat, const unsigned int vertexCount, IndexBuffer* const indexBuffer, const BufferUsage usage)
    : Buffer(vertexCount, vertexFormat->GetStride(), usage)
    , m_pVertexFormat(vertexFormat)
    , m_pIndexBuffer(indexBuffer)
{
    assert(vertexFormat != nullptr);
}

VertexBuffer::~VertexBuffer()
{}

VertexFormat* VertexBuffer::GetVertexFormat() const
{
    return m_pVertexFormat;
}

void VertexBuffer::SetIndexBuffer(IndexBuffer* const indexBuffer)
{
    m_pIndexBuffer = indexBuffer;
}

IndexBuffer* VertexBuffer::GetIndexBuffer() const
{
    return m_pIndexBuffer;
}

const bool VertexBuffer::HasPosition() const
{
    for (int i = 0, n = m_pVertexFormat->GetAttributeCount(); i < n; i++)
        if (m_pVertexFormat->GetAttributeSemantic(i) == VAS_POSITION)
            return true;

    return false;
}

const bool VertexBuffer::HasNormal() const
{
    for (int i = 0, n = m_pVertexFormat->GetAttributeCount(); i < n; i++)
        if (m_pVertexFormat->GetAttributeSemantic(i) == VAS_NORMAL)
            return true;

    return false;
}

const bool VertexBuffer::HasTangent() const
{
    for (int i = 0, n = m_pVertexFormat->GetAttributeCount(); i < n; i++)
        if (m_pVertexFormat->GetAttributeSemantic(i) == VAS_TANGENT)
            return true;

    return false;
}

const bool VertexBuffer::HasBinormal() const
{
    for (int i = 0, n = m_pVertexFormat->GetAttributeCount(); i < n; i++)
        if (m_pVertexFormat->GetAttributeSemantic(i) == VAS_BINORMAL)
            return true;

    return false;
}

const bool VertexBuffer::HasTexCoord(const unsigned int semanticIdx) const
{
    for (int i = 0, n = m_pVertexFormat->GetAttributeCount(); i < n; i++)
        if (m_pVertexFormat->GetAttributeSemantic(i) == VAS_TEXCOORD
            && m_pVertexFormat->GetSemanticIndex(i) == semanticIdx)
            return true;

    return false;
}

const bool VertexBuffer::HasColor(const unsigned int semanticIdx) const
{
    for (int i = 0, n = m_pVertexFormat->GetAttributeCount(); i < n; i++)
        if (m_pVertexFormat->GetAttributeSemantic(i) == VAS_COLOR
            && m_pVertexFormat->GetSemanticIndex(i) == semanticIdx)
            return true;

    return false;
}

const bool VertexBuffer::HasBlendIndices() const
{
    for (int i = 0, n = m_pVertexFormat->GetAttributeCount(); i < n; i++)
        if (m_pVertexFormat->GetAttributeSemantic(i) == VAS_BLENDINDICES)
            return true;

    return false;
}

const bool VertexBuffer::HasBlendWeight() const
{
    for (int i = 0, n = m_pVertexFormat->GetAttributeCount(); i < n; i++)
        if (m_pVertexFormat->GetAttributeSemantic(i) == VAS_BLENDWEIGHT)
            return true;

    return false;
}
