#ifndef RENDERSTATENVRHI_H
#define RENDERSTATENVRHI_H

#include "ResourceData.h"

#if ENABLE_NVRHI

#include <cstring>
#include <functional>
#include <string_view>

#include <nvrhi/nvrhi.h>

#include "RenderState.h"

namespace Synesthesia3D
{
    // The render state that the pipeline state depends on, as a compact key for the pipeline cache (see
    // RendererNVRHI::PipelineKey). Like the keys of Donut's pipeline caches (e.g. ForwardShadingPassPipelineKey), it holds
    // the inputs the NVRHI states are built from (see RenderStateNVRHI::Flush()), with == and a hash (std::hash, below):
    // NVRHI provides neither for its raster and depth-stencil states. It's compared and hashed as raw bytes, so it has
    // no padding.
    struct RenderStateKey
    {
        unsigned char   blendEnable;
        unsigned char   srcBlend;
        unsigned char   dstBlend;
        unsigned char   cullMode;
        unsigned char   zEnable;
        unsigned char   zFunc;
        unsigned char   zWrite;
        unsigned char   colorWriteMask;
        unsigned char   stencilEnable;
        unsigned char   stencilFunc;
        unsigned char   stencilMask;
        unsigned char   stencilWriteMask;
        unsigned char   stencilFail;
        unsigned char   stencilZFail;
        unsigned char   stencilPass;
        unsigned char   fillMode;
        int             depthBias;
        float           slopeScaledDepthBias;

        bool operator==(const RenderStateKey& other) const { return memcmp(this, &other, sizeof(*this)) == 0; }
        bool operator!=(const RenderStateKey& other) const { return !(*this == other); }
    };
    static_assert(sizeof(RenderStateKey) == 16 + 2 * 4, "RenderStateKey is compared as raw bytes, so it must not have padding");

    class RenderStateNVRHI : public RenderState
    {
    public:
        const bool SetScissor(const Vec2i size, const Vec2i offset = Vec2i(0, 0));
        void Reset();

        // State as of the last Flush()
        const nvrhi::RenderState& GetRenderStateNVRHI() const { return m_tRenderStateNVRHI; }
        const RenderStateKey& GetRenderStateKey() const { return m_tRenderStateKey; }
        const nvrhi::Color& GetBlendConstantColor() const { return m_tBlendConstantColor; }
        const unsigned char GetStencilRef() const { return m_nStencilRef; }

        // Returns the scissor rectangle to be used with the given viewport
        const nvrhi::Rect GetScissorRect(const nvrhi::Viewport& viewport) const;

    protected:
        RenderStateNVRHI();
        ~RenderStateNVRHI();

        const bool Flush();

        nvrhi::RenderState  m_tRenderStateNVRHI;
        RenderStateKey      m_tRenderStateKey;
        nvrhi::Color        m_tBlendConstantColor;
        unsigned char       m_nStencilRef;

        bool                m_bScissorRectSet;
        nvrhi::Rect         m_tScissorRect;

        friend class RendererNVRHI;
    };
}

namespace std
{
    // Like NVRHI's std::hash specializations, so that nvrhi::hash_combine() works with it
    template<> struct hash<Synesthesia3D::RenderStateKey>
    {
        size_t operator()(const Synesthesia3D::RenderStateKey& key) const noexcept
        {
            return hash<string_view>()(string_view((const char*)&key, sizeof(key)));
        }
    };
}

#endif // ENABLE_NVRHI

#endif // RENDERSTATENVRHI_H
