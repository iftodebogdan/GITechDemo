#ifndef RENDERTARGETD3D9_H
#define RENDERTARGETD3D9_H

#include <d3d9.h>

#include <Synesthesia3D/RenderTarget.h>

namespace Synesthesia3D
{
    class RenderTargetD3D9 : public RenderTarget
    {
    public:
        void    Enable();
        void    Disable();
        void    CopyColorBuffer(const unsigned int colorBufferIdx, Texture* texture);

        void    Bind();
        void    Unbind();

    protected:
        RenderTargetD3D9(const unsigned int targetCount, PixelFormat pixelFormat,
            const unsigned int width, const unsigned int height, bool hasMipmaps, bool hasDepthStencil, PixelFormat depthStencilFormat);
        RenderTargetD3D9(const unsigned int targetCount, PixelFormat pixelFormat,
            const float widthRatio, const float heightRatio, bool hasMipmaps, bool hasDepthStencil, PixelFormat depthStencilFormat);
        RenderTargetD3D9(const unsigned int targetCount,
            PixelFormat pixelFormatRT0, PixelFormat pixelFormatRT1, PixelFormat pixelFormatRT2, PixelFormat pixelFormatRT3,
            const unsigned int width, const unsigned int height, bool hasMipmaps, bool hasDepthStencil, PixelFormat depthStencilFormat);
        RenderTargetD3D9(const unsigned int targetCount,
            PixelFormat pixelFormatRT0, PixelFormat pixelFormatRT1, PixelFormat pixelFormatRT2, PixelFormat pixelFormatRT3,
            const float widthRatio, const float heightRatio, bool hasMipmaps, bool hasDepthStencil, PixelFormat depthStencilFormat);
        ~RenderTargetD3D9();

        void RetrieveDirect3DSurfaces();

        IDirect3DSurface9**     m_pColorSurface;
        IDirect3DSurface9*      m_pDepthSurface;

        // These are used in the Enable/Disable() flow in order to
        // save and restore render target 0 (i.e. the backbuffer)
        static IDirect3DSurface9*   ms_pBBColorSurfBkp;
        static IDirect3DSurface9*   ms_pBBDepthSurfBkp;

        friend class ResourceManagerD3D9;
    };
}

#endif // RENDERTARGETD3D9_H