/**
 * @file        RenderTargetNVRHI.cpp
 *
 * @note        This file is part of the "Synesthesia3D" graphics engine
 *
 * @copyright   Copyright (C) Iftode Bogdan-Marius <iftode.bogdan@gmail.com>
 *
 * @copyright
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 * @copyright
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 * @copyright
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <http://www.gnu.org/licenses/>.
 */

#include "stdafx.h"

#include "RenderTargetNVRHI.h"
using namespace Synesthesia3D;

#if ENABLE_NVRHI

#include "RendererNVRHI.h"
#include "ResourceManagerNVRHI.h"
#include "TextureNVRHI.h"
#include "MappingsNVRHI.h"

RenderTargetNVRHI::RenderTargetNVRHI(const unsigned int targetCount, PixelFormat pixelFormat,
    const unsigned int width, const unsigned int height, bool hasMipmaps, bool hasDepthStencil, PixelFormat depthStencilFormat)
    : RenderTarget(targetCount, pixelFormat, width, height, hasMipmaps, hasDepthStencil, depthStencilFormat)
{

}

RenderTargetNVRHI::RenderTargetNVRHI(const unsigned int targetCount, PixelFormat pixelFormat,
    const float widthRatio, const float heightRatio, bool hasMipmaps, bool hasDepthStencil, PixelFormat depthStencilFormat)
    : RenderTarget(targetCount, pixelFormat, widthRatio, heightRatio, hasMipmaps, hasDepthStencil, depthStencilFormat)
{

}

RenderTargetNVRHI::RenderTargetNVRHI(const unsigned int targetCount,
    PixelFormat pixelFormatRT0, PixelFormat pixelFormatRT1, PixelFormat pixelFormatRT2, PixelFormat pixelFormatRT3,
    const unsigned int width, const unsigned int height, bool hasMipmaps, bool hasDepthStencil, PixelFormat depthStencilFormat)
    : RenderTarget(targetCount, pixelFormatRT0, pixelFormatRT1, pixelFormatRT2, pixelFormatRT3, width, height, hasMipmaps, hasDepthStencil, depthStencilFormat)
{

}

RenderTargetNVRHI::RenderTargetNVRHI(const unsigned int targetCount,
    PixelFormat pixelFormatRT0, PixelFormat pixelFormatRT1, PixelFormat pixelFormatRT2, PixelFormat pixelFormatRT3,
    const float widthRatio, const float heightRatio, bool hasMipmaps, bool hasDepthStencil, PixelFormat depthStencilFormat)
    : RenderTarget(targetCount, pixelFormatRT0, pixelFormatRT1, pixelFormatRT2, pixelFormatRT3, widthRatio, heightRatio, hasMipmaps, hasDepthStencil, depthStencilFormat)
{

}

RenderTargetNVRHI::~RenderTargetNVRHI()
{
    // If this render target is still active, the renderer would be left with a dangling pointer
    assert(GetActiveRenderTarget() != this);

    m_pFramebuffer[0] = nullptr;
    m_pFramebuffer[1] = nullptr;
}

void RenderTargetNVRHI::Enable()
{
    RenderTarget::Enable();

    // Render targets with mips have them regenerated before they are sampled from
    for (unsigned int i = 0; i < m_nTargetCount; i++)
        static_cast<TextureNVRHI*>(m_pColorBuffer[i])->SetMipsDirty();

    RendererNVRHI::GetInstance()->OnRenderTargetChanged();
}

void RenderTargetNVRHI::Disable()
{
    // Disabling a render target re-enables the previous one (if any),
    // otherwise the back buffer becomes the active render target.
    RenderTarget::Disable();

    if (!GetActiveRenderTarget())
        RendererNVRHI::GetInstance()->OnRenderTargetChanged();
}

void RenderTargetNVRHI::CopyColorBuffer(const unsigned int colorBufferIdx, Texture* texture)
{
    // Not used by the client yet. Would require a readback through a staging texture.
    assert(false);
}

const bool RenderTargetNVRHI::AreFramebuffersValid() const
{
    if (!m_pFramebuffer[0] || !m_pFramebuffer[1])
        return false;

    unsigned int idx = 0;
    for (unsigned int i = 0; i < m_nTargetCount; i++, idx++)
        if (static_cast<const TextureNVRHI*>(m_pColorBuffer[i])->GetResourceId() != m_arrAttachmentIds[idx])
            return false;

    if (m_pDepthBuffer)
        if (static_cast<const TextureNVRHI*>(m_pDepthBuffer)->GetResourceId() != m_arrAttachmentIds[idx])
            return false;

    return true;
}

void RenderTargetNVRHI::CreateFramebuffers()
{
    m_arrAttachmentIds.clear();

    nvrhi::FramebufferDesc desc[2];

    for (unsigned int i = 0; i < m_nTargetCount; i++)
    {
        const TextureNVRHI* const colorBufferTex = static_cast<const TextureNVRHI*>(m_pColorBuffer[i]);
        assert(colorBufferTex != nullptr);

        m_arrAttachmentIds.push_back(colorBufferTex->GetResourceId());

        // Dummy color targets (i.e. PF_NONE, used for depth-only render targets) have no GPU resource
        if (!colorBufferTex->GetTextureNVRHI())
            continue;

        for (unsigned int srgb = 0; srgb < 2; srgb++)
        {
            desc[srgb].addColorAttachment(
                nvrhi::FramebufferAttachment()
                .setTexture(colorBufferTex->GetTextureNVRHI())
                .setFormat(colorBufferTex->GetFormatNVRHI(srgb != 0))
                .setMipLevel(0)
                .setArraySlice(0)
            );
        }
    }

    if (m_pDepthBuffer)
    {
        const TextureNVRHI* const depthBufferTex = static_cast<const TextureNVRHI*>(m_pDepthBuffer);
        assert(depthBufferTex->GetTextureNVRHI() != nullptr);

        m_arrAttachmentIds.push_back(depthBufferTex->GetResourceId());

        for (unsigned int srgb = 0; srgb < 2; srgb++)
            desc[srgb].setDepthAttachment(depthBufferTex->GetTextureNVRHI());
    }

    for (unsigned int srgb = 0; srgb < 2; srgb++)
    {
        m_pFramebuffer[srgb] = RendererNVRHI::GetInstance()->GetDevice()->createFramebuffer(desc[srgb]);
        assert(m_pFramebuffer[srgb]);
    }
}

nvrhi::IFramebuffer* const RenderTargetNVRHI::GetFramebuffer(const bool srgb)
{
    if (!AreFramebuffersValid())
        CreateFramebuffers();

    return m_pFramebuffer[srgb ? 1 : 0];
}

void RenderTargetNVRHI::Bind()
{
    // The textures are rebound by the resource manager. Framebuffers are created on demand.
    m_pFramebuffer[0] = nullptr;
    m_pFramebuffer[1] = nullptr;
}

void RenderTargetNVRHI::Unbind()
{
    m_pFramebuffer[0] = nullptr;
    m_pFramebuffer[1] = nullptr;
}

#endif // ENABLE_NVRHI
