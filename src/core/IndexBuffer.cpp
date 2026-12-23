#include "stdafx.h"

#include <Synesthesia3D/IndexBuffer.h>
using namespace Synesthesia3D;

const unsigned int IndexBuffer::IndexBufferFormatSize[IBF_MAX] =
{
    2,  // IBF_INDEX16
    4,  // IBF_INDEX32
};

IndexBuffer::IndexBuffer(const unsigned int indexCount, const IndexBufferFormat indexFormat, const BufferUsage usage)
    : Buffer(indexCount, IndexBufferFormatSize[indexFormat], usage)
    , m_eIndexFormat(indexFormat)
{}

IndexBuffer::~IndexBuffer()
{}

void IndexBuffer::SetIndex(const unsigned int indexIdx, const unsigned int indexVal)
{
    assert(indexIdx < GetElementCount());
    memcpy(GetData() + (indexIdx * GetElementSize()), &indexVal, GetElementSize());
}

void IndexBuffer::SetIndex(const unsigned short indexIdx, const unsigned int indexVal)
{
    assert(indexIdx < GetElementCount());
    memcpy(GetData() + (indexIdx * GetElementSize()), &indexVal, GetElementSize());
}

void IndexBuffer::SetIndices(const unsigned int* const indicesVal, const unsigned int idxCount, const unsigned int offset)
{
    assert(offset + idxCount <= GetElementCount());
    assert(GetIndexFormat() == IBF_INDEX32);

    if(GetIndexFormat() == IBF_INDEX32)
        memcpy(GetData() + (offset * GetElementSize()), indicesVal, idxCount * GetElementSize());
    else
    {
        for (unsigned int i = 0; i < idxCount; i++)
            SetIndex(i + offset, indicesVal[i]);
    }
}

void IndexBuffer::SetIndices(const unsigned short* const indicesVal, const unsigned int idxCount, const unsigned int offset)
{
    assert(offset + idxCount <= GetElementCount());
    assert(GetIndexFormat() == IBF_INDEX16);

    if (GetIndexFormat() == IBF_INDEX16)
        memcpy(GetData() + (offset * GetElementSize()), indicesVal, idxCount * GetElementSize());
    else
    {
        for (unsigned int i = 0; i < idxCount; i++)
            SetIndex(i + offset, indicesVal[i]);
    }
}

const IndexBufferFormat IndexBuffer::GetIndexFormat() const
{
    return m_eIndexFormat;
}

const unsigned int IndexBuffer::GetIndex(const unsigned int indexIdx) const
{
    assert(indexIdx < GetElementCount());
    return (indexIdx < GetElementCount() ? ((unsigned int*)GetData())[indexIdx] : ~0u);
}
