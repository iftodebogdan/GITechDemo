#ifndef VERTEXBUFFERNULL_H
#define VERTEXBUFFERNULL_H

#include <Synesthesia3D/VertexBuffer.h>

namespace Synesthesia3D
{
    class VertexFormatNULL;
    class IndexBufferNULL;

    //This is the NULL implementation of the VertexBuffer class
    class VertexBufferNULL : public VertexBuffer
    {
    public:
        void    Enable(const unsigned int /*offset = 0*/) {}
        void    Disable() {}
        void    Lock(const BufferLocking /*lockMode*/) {}
        void    Unlock() {}
        void    Update() {}

        void    Bind() {}
        void    Unbind() {}

    private:
        VertexBufferNULL(
            VertexFormatNULL* const vertexFormat, const unsigned int vertexCount,
            IndexBufferNULL* const indexBuffer = nullptr, const BufferUsage usage = BU_STATIC)
            : VertexBuffer((VertexFormat*)vertexFormat, vertexCount, (IndexBuffer*)indexBuffer, usage) {}
        ~VertexBufferNULL() {}

        friend class ResourceManagerNULL;
    };
}

#endif //VERTEXBUFFERNULL_H
