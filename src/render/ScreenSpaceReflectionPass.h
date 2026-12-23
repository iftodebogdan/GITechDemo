#ifndef SCREEN_SPACE_REFLECTION_PASS_H_
#define SCREEN_SPACE_REFLECTION_PASS_H_

#include "FrameworkTypes.h"

namespace Synesthesia3D
{
    class RenderTarget;
}

namespace GITechDemoApp
{
    class ScreenSpaceReflectionPass : public RenderPass
    {
        IMPLEMENT_RENDER_PASS(ScreenSpaceReflectionPass)

    private:
        void CopyLightAccumulationBuffer();
        void ApplyScreenSpaceReflection();

        Synesthesia3D::RenderTarget*    m_pLightAccumulationBufferCopyRT;
        unsigned int                    m_nLightAccumulationBufferCopyRTIdx;
    };
}

#endif //SCREEN_SPACE_REFLECTION_PASS_H_
