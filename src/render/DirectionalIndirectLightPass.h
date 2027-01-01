#pragma once

#include <glm/glm.hpp>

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
