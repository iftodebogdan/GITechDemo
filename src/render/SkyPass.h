#ifndef SKY_PASS_H_
#define SKY_PASS_H_

#include "FrameworkTypes.h"

namespace Synesthesia3D
{
    class VertexBuffer;
}

namespace GITechDemoApp
{
    using namespace Synesthesia3D;

    class SkyPass : public RenderPass
    {
        IMPLEMENT_RENDER_PASS(SkyPass)

    private:
        // A cube used to draw the sky
        VertexBuffer*   m_pSkyBoxCube;
        unsigned int    m_nSkyBoxCubeIdx;
    };
}

#endif //SKY_PASS_H_