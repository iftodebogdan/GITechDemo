#ifndef RENDERSTATENVRHI_H
#define RENDERSTATENVRHI_H

#include "ResourceData.h"

#if ENABLE_NVRHI

#include <nvrhi/nvrhi.h>

#include "RenderState.h"

namespace Synesthesia3D
{
    class RenderStateNVRHI : public RenderState
    {
    public:
        const bool SetScissor(const Vec2i size, const Vec2i offset = Vec2i(0, 0));
        void Reset();

        // State as of the last Flush()
        const nvrhi::RenderState& GetRenderStateNVRHI() const { return m_tRenderStateNVRHI; }
        const unsigned long long GetRenderStateHash() const { return m_nRenderStateHash; }
        const nvrhi::Color& GetBlendConstantColor() const { return m_tBlendConstantColor; }
        const unsigned char GetStencilRef() const { return m_nStencilRef; }

        // Returns the scissor rectangle to be used with the given viewport
        const nvrhi::Rect GetScissorRect(const nvrhi::Viewport& viewport) const;

    protected:
        RenderStateNVRHI();
        ~RenderStateNVRHI();

        const bool Flush();

        nvrhi::RenderState  m_tRenderStateNVRHI;
        unsigned long long  m_nRenderStateHash;
        nvrhi::Color        m_tBlendConstantColor;
        unsigned char       m_nStencilRef;

        bool                m_bScissorRectSet;
        nvrhi::Rect         m_tScissorRect;

        friend class RendererNVRHI;
    };
}

#endif // ENABLE_NVRHI

#endif // RENDERSTATENVRHI_H
