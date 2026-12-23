#ifndef HDR_DOWNSAMPLE_FOR_BLOOM_PASS_H_
#define HDR_DOWNSAMPLE_FOR_BLOOM_PASS_H_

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

#endif //HDR_DOWNSAMPLE_FOR_BLOOM_PASS_H_