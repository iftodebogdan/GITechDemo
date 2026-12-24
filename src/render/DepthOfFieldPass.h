#pragma once

#include "FrameworkTypes.h"

namespace GITechDemoApp
{
    class DepthOfFieldPass : public RenderPass
    {
        IMPLEMENT_RENDER_PASS(DepthOfFieldPass)

    private:
        void AutofocusPass();
        void AccumulateDoFEffect();
        void CalculateBlurFactor();
        void ApplyDoF();
    };
}
