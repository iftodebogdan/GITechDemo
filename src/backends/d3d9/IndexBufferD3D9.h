#ifndef INDEXBUFFERD3D9_H
#define INDEXBUFFERD3D9_H

#include <d3d9.h>
#include <Synesthesia3D/IndexBuffer.h>

namespace Synesthesia3D
{
    class IndexBufferD3D9 : public IndexBuffer
    {
    public:
        void    Enable();
        void    Disable();
        void    Lock(const BufferLocking lockMode);
        void    Unlock();
        void    Update();

        void    Bind();
        void    Unbind();

    private:
        IndexBufferD3D9(
            const unsigned int indexCount, const IndexBufferFormat indexFormat,
            const BufferUsage usage = BU_STATIC);
        ~IndexBufferD3D9();

        IDirect3DIndexBuffer9* m_pIndexBuffer;

        // A temporary pointer used in the Lock->Update->Unlock flow
        void*   m_pTempBuffer;

        friend class ResourceManagerD3D9;
    };
}

#endif //INDEXBUFFERD3D9_H
