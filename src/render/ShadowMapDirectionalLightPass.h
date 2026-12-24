#pragma once

#include "FrameworkTypes.h"

namespace GITechDemoApp
{
    class ShadowMapDirectionalLightPass : public RenderPass
    {
        IMPLEMENT_RENDER_PASS(ShadowMapDirectionalLightPass)

    private:
        void UpdateSceneAABB();
    };
}
