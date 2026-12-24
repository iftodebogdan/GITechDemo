#pragma once

#include "FrameworkTypes.h"

namespace Synesthesia3D
{
    class RenderTarget;
}

namespace GITechDemoApp
{
    class CopyToBackBufferPass : public RenderPass
    {
        IMPLEMENT_RENDER_PASS(CopyToBackBufferPass)

    private:
        Synesthesia3D::RenderTarget*    m_pFinalImageBuffer;
    };
}
