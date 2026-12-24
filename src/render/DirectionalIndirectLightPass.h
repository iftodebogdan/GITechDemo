#pragma once

#include "gmtl/gmtl.h"
using namespace gmtl;

#include "FrameworkTypes.h"

namespace GITechDemoApp
{
    class DirectionalIndirectLightPass : public RenderPass
    {
        IMPLEMENT_RENDER_PASS(DirectionalIndirectLightPass)

    private:
        void Blur();
        void Upscale();
    };
}
