#pragma once

#include "FrameworkTypes.h"

namespace GITechDemoApp
{
    class RenderTarget;

    class SSAOPass : public RenderPass
    {
        IMPLEMENT_RENDER_PASS(SSAOPass)

    private:
        void CalculateSSAO();
        void BlurSSAO();
        void ApplySSAO();

        RenderTarget**  SSAOBuffer;
        unsigned int    BlurKernelCount;
    };
}
