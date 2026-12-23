#include "stdafx.h"

#include <Synesthesia3D/Renderer.h>
#include <Synesthesia3D/Buffer.h>
using namespace Synesthesia3D;

Buffer::Buffer(const unsigned int elementCount, const unsigned int elementSize, const BufferUsage usage)
    : m_nElementCount(elementCount)
    , m_nElementSize(elementSize)
    , m_eBufferUsage(usage)
    , m_nSize(elementCount * elementSize)
    , m_pData(nullptr)
{
    assert(elementCount >= 0);
    assert(elementSize >= 0);
    assert(usage >= 0 && usage < BU_MAX);

    // In order to save some memory, do not allocate render target data in main
    // memory, unless it is actually required (e.g. RenderTarget::CopyColorBuffer() )
    // The render target's shadow copy will be initialized when calling
    // Texture::GetMipData() for the first time.
    if (elementCount > 0 && elementSize > 0 && usage != BU_RENDERTAGET)
    {
        m_pData = new s3dByte[m_nSize];
        assert(m_pData != nullptr);
        memset(m_pData, 0, m_nSize);
    }
}

Buffer::~Buffer()
{
    delete[] m_pData;
}

const unsigned int Buffer::GetElementCount() const
{
    return m_nElementCount;
}

const unsigned int Buffer::GetElementSize() const
{
    return m_nElementSize;
}

const BufferUsage Buffer::GetUsage() const
{
    return m_eBufferUsage;
}

const unsigned int Buffer::GetSize() const
{
    return m_nSize;
}

s3dByte* Buffer::GetData() const
{
    return m_pData;
}
