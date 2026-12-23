#ifndef DIRECTIONAL_INDIRECT_LIGHT_PASS_H_
#define DIRECTIONAL_INDIRECT_LIGHT_PASS_H_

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

#endif //DIRECTIONAL_INDIRECT_LIGHT_PASS_H_