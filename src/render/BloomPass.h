#pragma once

#include "FrameworkTypes.h"

namespace GITechDemoApp
{
    class BloomPass : public RenderPass
    {
        IMPLEMENT_RENDER_PASS(BloomPass)

    private:
        void BloomBrightnessFilter();
        void BloomBlur();
        void BloomApply();
    };
}
