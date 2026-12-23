#ifndef VERTEXFORMATD3D9_H
#define VERTEXFORMATD3D9_H

#include <d3d9.h>
#include <Synesthesia3D/VertexFormat.h>

namespace Synesthesia3D
{
    //This is the D3D9 implementation of the VertexFormat class
    class VertexFormatD3D9 : public VertexFormat
    {
    public:
        void    Enable();
        void    Disable();
        void    Update();

        void    Bind();
        void    Unbind();

    private:
        VertexFormatD3D9(const unsigned int attributeCount);
        ~VertexFormatD3D9();

        D3DVERTEXELEMENT9 m_pVertexElements[VF_MAX_ATTRIBUTES + 1];
        IDirect3DVertexDeclaration9* m_pVertexDeclaration;

        friend class ResourceManagerD3D9;
    };
}

#endif //VERTEXFORMATD3D9_H
