#ifndef RENDERTARGETNVRHI_H
#define RENDERTARGETNVRHI_H

#include "ResourceData.h"

#if ENABLE_NVRHI

#include <nvrhi/nvrhi.h>

#include "RenderTarget.h"

namespace Synesthesia3D
{
    class RenderTargetNVRHI : public RenderTarget
    {
    public:
        void Enable() override;
        void Disable() override;
        void CopyColorBuffer(const unsigned int colorBufferIdx, Texture* texture) override;

        void Bind() override;
        void Unbind() override;

        // Returns the framebuffer for this render target, with linear or sRGB color views. Framebuffers
        // are (re)created on demand, since the underlying textures may be recreated (e.g. on resolution change).
        nvrhi::IFramebuffer* const GetFramebuffer(const bool srgb);

        // Bit i is set if the framebuffers' color attachment i has an emulated alpha channel (see
        // RendererNVRHI::IsAlphaEmulated()). Attachment indices skip the dummy color buffers, like CreateFramebuffers().
        const unsigned int GetAlphaEmulatedAttachmentMask() const;

    protected:
        RenderTargetNVRHI(const unsigned int targetCount, PixelFormat pixelFormat,
            const unsigned int width, const unsigned int height, bool hasMipmaps, bool hasDepthStencil, PixelFormat depthStencilFormat);
        RenderTargetNVRHI(const unsigned int targetCount, PixelFormat pixelFormat,
            const float widthRatio, const float heightRatio, bool hasMipmaps, bool hasDepthStencil, PixelFormat depthStencilFormat);
        RenderTargetNVRHI(const unsigned int targetCount,
            PixelFormat pixelFormatRT0, PixelFormat pixelFormatRT1, PixelFormat pixelFormatRT2, PixelFormat pixelFormatRT3,
            const unsigned int width, const unsigned int height, bool hasMipmaps, bool hasDepthStencil, PixelFormat depthStencilFormat);
        RenderTargetNVRHI(const unsigned int targetCount,
            PixelFormat pixelFormatRT0, PixelFormat pixelFormatRT1, PixelFormat pixelFormatRT2, PixelFormat pixelFormatRT3,
            const float widthRatio, const float heightRatio, bool hasMipmaps, bool hasDepthStencil, PixelFormat depthStencilFormat);
        ~RenderTargetNVRHI();

        const bool AreFramebuffersValid() const;
        void CreateFramebuffers();

        nvrhi::FramebufferHandle m_pFramebuffer[2]; // [0] linear, [1] sRGB
        std::vector<unsigned long long> m_arrAttachmentIds; // Resource IDs of the textures used to create the framebuffers

        friend class ResourceManagerNVRHI;
    };
}

#endif // ENABLE_NVRHI

#endif // RENDERTARGETNVRHI_H
