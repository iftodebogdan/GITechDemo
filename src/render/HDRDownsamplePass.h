#pragma once

#include "FrameworkTypes.h"

namespace GITechDemoApp
{
    class RenderTarget;

    class HDRDownsamplePass : public RenderPass
    {
        IMPLEMENT_RENDER_PASS(HDRDownsamplePass)

    private:
        void DownsamplePass(GITechDemoApp::RenderTarget* const pSource, GITechDemoApp::RenderTarget* const pDest);
    };
}
