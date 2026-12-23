#ifndef VERTEXBUFFERD3D9_H
#define VERTEXBUFFERD3D9_H

#include <d3d9.h>
#include <Synesthesia3D/VertexBuffer.h>

namespace Synesthesia3D
{
    class VertexFormatD3D9;
    class IndexBufferD3D9;

    //This is the D3D9 implementation of the VertexBuffer class
    class VertexBufferD3D9 : public VertexBuffer
    {
    public:
        void    Enable(const unsigned int offset = 0);
        void    Disable();
        void    Lock(const BufferLocking lockMode);
        void    Unlock();
        void    Update();

        void    Bind();
        void    Unbind();

    private:
        VertexBufferD3D9(
            VertexFormatD3D9* const vertexFormat, const unsigned int vertexCount,
            IndexBufferD3D9* const indexBuffer = nullptr, const BufferUsage usage = BU_STATIC);
        ~VertexBufferD3D9();

        IDirect3DVertexBuffer9*     m_pVertexBuffer;

        // A temporary pointer used in the Lock->Update->Unlock flow
        void*                       m_pTempBuffer;

        friend class ResourceManagerD3D9;
    };
}

#endif //VERTEXBUFFERD3D9_H
