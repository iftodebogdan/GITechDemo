#pragma once

#include "FrameworkTypes.h"

namespace GITechDemoApp
{
    class RenderTarget;

    class HDRDownsampleForBloomPass : public RenderPass
    {
        IMPLEMENT_RENDER_PASS(HDRDownsampleForBloomPass)

    private:
        void DownsampleForBloomPass(GITechDemoApp::RenderTarget* const pSource, GITechDemoApp::RenderTarget* const pDest);
    };
}
