#ifndef COPY_TO_BACK_BUFFER_PASS_H_
#define COPY_TO_BACK_BUFFER_PASS_H_

#include "FrameworkTypes.h"

namespace Synesthesia3D
{
    class RenderTarget;
}

namespace GITechDemoApp
{
    class CopyToBackBufferPass : public RenderPass
    {
        IMPLEMENT_RENDER_PASS(CopyToBackBufferPass)

    private:
        Synesthesia3D::RenderTarget*    m_pFinalImageBuffer;
    };
}

#endif // COPY_TO_BACK_BUFFER_PASS_H_