#pragma once

#include "FrameworkTypes.h"

namespace GITechDemoApp
{
    class MotionBlurPass : public RenderPass
    {
        IMPLEMENT_RENDER_PASS(MotionBlurPass)

    private:
        void CalculateMotionBlur();
        void ApplyMotionBlur();
    };
}
