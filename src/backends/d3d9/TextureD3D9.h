#ifndef TEXTURED3D9_H
#define TEXTURED3D9_H

#include <d3d9.h>
#include <Synesthesia3D/Texture.h>
#include "MappingsD3D9.h"

namespace Synesthesia3D
{
    class TextureD3D9 : public Texture
    {
    public:
        void        Enable(const unsigned int texUnit) const;
        void        Disable(const unsigned int texUnit) const;
        const bool  Lock(const unsigned int mipmapLevel, const BufferLocking lockMode);
        const bool  Lock(const CubeFace cubeFace, const unsigned int mipmapLevel, const BufferLocking lockMode);
        void        Unlock();
        void        Update();

        void        Bind();
        void        Unbind();

        const unsigned int  GetCubeFaceIndex(const CubeFace cubeFace) const { return CubeFaceIndexD3D9[cubeFace]; }

        IDirect3DBaseTexture9* const    GetTextureD3D9() const { return m_pTexture; }

    private:
        TextureD3D9(
            const PixelFormat pixelFormat, const TextureType texType,
            const unsigned int sizeX, const unsigned int sizeY = 1, const unsigned int sizeZ = 1,
            const unsigned int mipCount = 0, const BufferUsage usage = BU_TEXTURE);
        ~TextureD3D9();

        IDirect3DBaseTexture9* m_pTexture;

        // A temporary pointer used in the Lock->Update->Unlock flow
        void*           m_pTempBuffer;
        unsigned int    m_nRowPitch;
        unsigned int    m_nDepthPitch;

        friend class ResourceManagerD3D9;
    };
}

#endif //TEXTURED3D9_H