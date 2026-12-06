#ifndef LIGHTING_PASS_H_
#define LIGHTING_PASS_H_

#include "RenderPass.h"

namespace GITechDemoApp
{
    class LightingPass : public RenderPass
    {
        IMPLEMENT_RENDER_PASS(LightingPass)
    };
}

#endif //LIGHTING_PASS_H_