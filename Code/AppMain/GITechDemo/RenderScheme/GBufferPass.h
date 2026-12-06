#ifndef GBUFFER_PASS_H_
#define GBUFFER_PASS_H_

#include "RenderPass.h"

namespace GITechDemoApp
{
    class GBufferPass : public RenderPass
    {
        IMPLEMENT_RENDER_PASS(GBufferPass)
    };
}

#endif //GBUFFER_PASS_H_