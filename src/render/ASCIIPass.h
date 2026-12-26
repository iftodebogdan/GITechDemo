#pragma once

#include "FrameworkTypes.h"

namespace Synesthesia3D
{
    class RenderTarget;
}

namespace GITechDemoApp
{
    class ASCIIPass : public RenderPass
    {
        IMPLEMENT_RENDER_PASS(ASCIIPass)

    private:
        void CopySourceImageAndGenerateMips();
        void ApplyASCIIEffect();

        Synesthesia3D::RenderTarget* m_pSourceImageMipChain;
        Synesthesia3D::Handle<Synesthesia3D::RenderTarget> m_hSourceImageMipChain;
    };
}
