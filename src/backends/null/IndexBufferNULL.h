#ifndef INDEXBUFFERNULL_H
#define INDEXBUFFERNULL_H

#include <Synesthesia3D/IndexBuffer.h>

namespace Synesthesia3D
{
    class IndexBufferNULL : public IndexBuffer
    {
    public:
        void    Enable() {}
        void    Disable() {}
        void    Lock(const BufferLocking /*lockMode*/) {}
        void    Unlock() {}
        void    Update() {}

        void    Bind() {}
        void    Unbind() {}

    private:
        IndexBufferNULL::IndexBufferNULL(
            const unsigned int indexCount, const IndexBufferFormat indexFormat,
            const BufferUsage usage = BU_STATIC)
            : IndexBuffer(indexCount, indexFormat, usage) {}
        IndexBufferNULL::~IndexBufferNULL() {}

        friend class ResourceManagerNULL;
    };
}

#endif //INDEXBUFFERNULL_H
